//! Half-plane intersection: the region on the left of every one of n directed lines, in O(n log n).
//!
//! Sort the lines by direction. Then go through them in that order, keeping a deque of the lines
//! that still bound the region. A new line can make the corner at either end of the deque
//! infeasible: pop that end, and repeat. Finally trim the ends against each other. The corners
//! between neighbouring lines in the deque are the corners of the region.

use std::cmp::Ordering;

use algoviz::prelude::*;

const EPS: f64 = 1e-9; // how far outside a half-plane a point must be to count as outside it

type Point = (f64, f64);

/// The points to the left of the directed line through (px, py) with direction (dx, dy).
#[derive(Clone)]
struct HalfPlane {
    name: String,
    px: f64,
    py: f64,
    dx: f64,
    dy: f64,
}

impl HalfPlane {
    /// Is (x, y) strictly to the right of the line?
    fn outside(&self, (x, y): Point) -> bool {
        self.dx * (y - self.py) - self.dy * (x - self.px) < -EPS
    }
}

/// Does the direction point into the upper half (angles from 0 up to, not including, 180 degrees)?
fn upper(h: &HalfPlane) -> bool {
    h.dy > 0.0 || (h.dy == 0.0 && h.dx > 0.0)
}

/// Order by the angle of the direction, counter-clockwise from the positive x axis, without computing it.
fn by_direction(a: &HalfPlane, b: &HalfPlane) -> Ordering {
    if upper(a) != upper(b) {
        return if upper(a) { Ordering::Less } else { Ordering::Greater };
    }
    let turn = a.dx * b.dy - a.dy * b.dx;
    if turn != 0.0 {
        return if turn > 0.0 { Ordering::Less } else { Ordering::Greater };
    }
    Ordering::Equal
}

/// Where the two lines cross. They must not be parallel.
fn meet(a: &HalfPlane, b: &HalfPlane) -> Point {
    let t = ((b.px - a.px) * b.dy - (b.py - a.py) * b.dx) / (a.dx * b.dy - a.dy * b.dx);
    (a.px + t * a.dx, a.py + t * a.dy)
}

fn parallel(a: &HalfPlane, b: &HalfPlane) -> bool {
    a.dx * b.dy - a.dy * b.dx == 0.0
}

/// Two points far along the line either way, so that the drawing, clipped to the plane, crosses it.
fn line_ends(plane: &TracedPlane, h: &HalfPlane) -> [Point; 2] {
    let span = plane.x_max() - plane.x_min() + plane.y_max() - plane.y_min();
    let reach = span / h.dx.abs().max(h.dy.abs());
    [(h.px - reach * h.dx, h.py - reach * h.dy), (h.px + reach * h.dx, h.py + reach * h.dy)]
}

/// Draw the corners between neighbouring lines in the deque: the boundary of the region so far.
fn show_chain(plane: &TracedPlane, deque: &[HalfPlane], closed: bool) {
    let mut corners = Vec::new();
    for k in 0..deque.len().saturating_sub(1) {
        corners.push(meet(&deque[k], &deque[k + 1]));
    }
    if closed {
        corners.push(meet(&deque[deque.len() - 1], &deque[0]));
    }
    plane.path("region", &corners, closed, if closed { "done" } else { "active" });
}

/// The area of a polygon whose corners run counter-clockwise (the shoelace formula).
fn area(corners: &[Point]) -> f64 {
    let mut twice = 0.0;
    for k in 0..corners.len() {
        let (x0, y0) = corners[k];
        let (x1, y1) = corners[(k + 1) % corners.len()];
        twice += x0 * y1 - x1 * y0;
    }
    twice / 2.0
}

/// Report the corners and the area of the region.
fn finish(plane: &TracedPlane, t: &Tracer, corners: Vec<Point>) -> Vec<Point> {
    if corners.is_empty() {
        plane.path("region", &[], false, None);
    }
    t.set("corners", corners.len());
    t.set("area", area(&corners));
    corners
}

/// A line no longer bounds the region: grey it out.
fn drop(plane: &TracedPlane, h: &HalfPlane) {
    plane.path(&h.name, &line_ends(plane, h), false, "rejected");
}

/// Return the corners of the region inside every half-plane, counter-clockwise; empty if there is none.
fn intersect(plane: &TracedPlane, text: &mut TracedText, t: &Tracer, lines: &[HalfPlane]) -> Vec<Point> {
    let mut order: Vec<usize> = (0..lines.len()).collect();
    order.sort_by(|&i, &j| by_direction(&lines[i], &lines[j]).then(i.cmp(&j)));
    let mut deque: Vec<HalfPlane> = Vec::new();
    for i in order {
        let h = &lines[i];
        plane.path(&h.name, &line_ends(plane, h), false, "pivot");
        // A corner at either end of the deque that lies outside the new half-plane is cut off.
        while deque.len() >= 2 && h.outside(meet(&deque[deque.len() - 1], &deque[deque.len() - 2])) {
            let last = deque.pop().unwrap();
            drop(plane, &last);
            text.remove(deque.len(), 1);
            show_chain(plane, &deque, false);
        }
        while deque.len() >= 2 && h.outside(meet(&deque[0], &deque[1])) {
            let first = deque.remove(0);
            drop(plane, &first);
            text.remove(0, 1);
            show_chain(plane, &deque, false);
        }
        if !deque.is_empty() && parallel(h, &deque[deque.len() - 1]) {
            let back = &deque[deque.len() - 1];
            if h.dx * back.dx + h.dy * back.dy < 0.0 {
                t.note(format!("{} faces {} with nothing between them: the region is empty", h.name, back.name));
                return finish(plane, t, Vec::new());
            }
            if !h.outside((back.px, back.py)) {
                drop(plane, h); // the same direction, but further out: it adds nothing
                continue;
            }
            let last = deque.pop().unwrap(); // the same direction, further in: it replaces the last line
            drop(plane, &last);
            text.remove(deque.len(), 1);
        }
        deque.push(h.clone());
        text.append(&h.name);
        plane.path(&h.name, &line_ends(plane, h), false, "active");
        show_chain(plane, &deque, false);
    }

    // The two ends can still cut each other off.
    while deque.len() >= 3 && deque[0].outside(meet(&deque[deque.len() - 1], &deque[deque.len() - 2])) {
        let last = deque.pop().unwrap();
        drop(plane, &last);
        text.remove(deque.len(), 1);
        show_chain(plane, &deque, false);
    }
    while deque.len() >= 3 && deque[deque.len() - 1].outside(meet(&deque[0], &deque[1])) {
        let first = deque.remove(0);
        drop(plane, &first);
        text.remove(0, 1);
        show_chain(plane, &deque, false);
    }
    if deque.len() < 3 || parallel(&deque[deque.len() - 1], &deque[0]) {
        t.note("Too few lines are left to close a region: it is empty");
        return finish(plane, t, Vec::new());
    }
    let mut corners = Vec::new();
    for k in 0..deque.len() {
        corners.push(meet(&deque[k], &deque[(k + 1) % deque.len()]));
    }
    if area(&corners) <= EPS {
        // The sweep assumes the answer has some area; when the lines only touch, what is left is a sliver of nothing.
        t.note("The lines leave at most a point or a segment: no region");
        return finish(plane, t, Vec::new());
    }
    show_chain(plane, &deque, true);
    finish(plane, t, corners)
}

pub fn run(input: &Json, t: &Tracer) {
    t.legend("pivot", "Line being added");
    t.legend("active", "Line in the deque");
    t.legend("rejected", "Line dropped");
    t.legend("done", "Region");
    let mut plane = t.plane("plane", &input["plane"]);
    let mut lines = Vec::new();
    for (k, line) in input["lines"].as_array().iter().enumerate() {
        let x0 = line[0].as_f64();
        let y0 = line[1].as_f64();
        let x1 = line[2].as_f64();
        let y1 = line[3].as_f64();
        let h = HalfPlane { name: ((b'A' + k as u8) as char).to_string(), px: x0, py: y0, dx: x1 - x0, dy: y1 - y0 };
        plane.path(&h.name, &line_ends(&plane, &h), false, None);
        plane.add_with((x0 + x1) / 2.0, (y0 + y1) / 2.0, h.name.as_str(), "dot");
        lines.push(h);
    }
    // The four sides of the plane, counter-clockwise, keep the region bounded.
    let x_min = plane.x_min();
    let x_max = plane.x_max();
    let y_min = plane.y_min();
    let y_max = plane.y_max();
    let side = |name: &str, px: f64, py: f64, dx: f64, dy: f64| HalfPlane { name: name.to_string(), px, py, dx, dy };
    lines.push(side("s", x_min, y_min, 1.0, 0.0));
    lines.push(side("e", x_max, y_min, 0.0, 1.0));
    lines.push(side("n", x_max, y_max, -1.0, 0.0));
    lines.push(side("w", x_min, y_max, 0.0, -1.0));
    let mut text = t.text("deque", "");
    intersect(&plane, &mut text, t, &lines);
}
