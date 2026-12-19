//! Andrew's monotone chain: the convex hull from points sorted by x, as a lower and an upper chain.

use algoviz::prelude::*;

/// Point names: A, B, ..., Z, then A1, B1, ...
fn name(i: usize) -> String {
    let letter = ((b'A' + (i % 26) as u8) as char).to_string();
    if i < 26 { letter } else { format!("{letter}{}", i / 26) }
}

/// Twice the signed area of the triangle o, a, b. Positive when the walk o -> a -> b turns left
/// (counter-clockwise), negative when it turns right, zero when the three points lie on one line.
fn cross(plane: &TracedPlane, o: usize, a: usize, b: usize) -> f64 {
    let ax = plane.x(a) - plane.x(o);
    let ay = plane.y(a) - plane.y(o);
    let bx = plane.x(b) - plane.x(o);
    let by = plane.y(b) - plane.y(o);
    ax * by - ay * bx
}

/// The turn test: does the walk a -> b -> c turn left at b?
fn turns_left(plane: &TracedPlane, t: &Tracer, a: usize, b: usize, c: usize) -> bool {
    plane.pair(b, c);
    let turn = cross(plane, a, b, c);
    t.set(
        "turn",
        if turn > 0.0 {
            "left"
        } else if turn < 0.0 {
            "right"
        } else {
            "straight"
        },
    );
    turn > 0.0
}

/// Where the points are, for drawing a line through them.
fn corners(plane: &TracedPlane, points: &[usize]) -> Vec<(f64, f64)> {
    points.iter().map(|&p| (plane.x(p), plane.y(p))).collect()
}

/// Walk the points in the given order, keeping only left turns: one half of the hull.
/// A point popped here is ruled out, unless it is in `kept`, the half found before.
fn chain(plane: &TracedPlane, t: &Tracer, order: &[usize], label: &str, kept: &[usize]) -> Vec<usize> {
    let mut hull: Vec<usize> = Vec::new(); // a stack: the last element is the top
    for &p in order {
        // While the walk does not turn left at the top of the stack, the top is not a corner: pop it.
        while hull.len() >= 2 && !turns_left(plane, t, hull[hull.len() - 2], hull[hull.len() - 1], p) {
            let top = hull[hull.len() - 1];
            if !kept.contains(&top) {
                plane.mark(top, "rejected");
            }
            hull.pop();
            plane.path(label, &corners(plane, &hull), false, "active");
        }
        hull.push(p);
        if hull.len() == 1 {
            plane.path(label, &corners(plane, &hull), false, "active");
        } else {
            plane.extend(label, plane.x(p), plane.y(p));
        }
    }
    plane.path(label, &corners(plane, &hull), false, "done");
    hull
}

/// Return the corners of the convex hull, counter-clockwise from the leftmost point.
/// The points must be distinct.
fn monotone_chain(plane: &TracedPlane, t: &Tracer, points: &[usize]) -> Vec<usize> {
    // Left to right, and bottom to top where x is the same. Every point has its own place.
    let mut order = points.to_vec();
    order.sort_by(|&a, &b| {
        if plane.x(a) != plane.x(b) {
            return plane.x(a).partial_cmp(&plane.x(b)).unwrap();
        }
        if plane.y(a) != plane.y(b) {
            return plane.y(a).partial_cmp(&plane.y(b)).unwrap();
        }
        a.cmp(&b)
    });
    plane.path("sorted order", &corners(plane, &order), false, None);
    let mut hull;
    if order.len() <= 1 {
        hull = order.clone();
    } else {
        // The lower hull, left to right; then the upper hull, right to left.
        let lower = chain(plane, t, &order, "lower hull", &[]);
        plane.mark_all(&lower, "done");
        // Points ruled out below may still be corners of the upper hull.
        let mut left_out = Vec::new();
        for &p in &order {
            if !lower.contains(&p) {
                left_out.push(p);
            }
        }
        if !left_out.is_empty() {
            plane.mark_all(&left_out, "idle");
        }
        let backwards: Vec<usize> = order.iter().rev().copied().collect();
        let upper = chain(plane, t, &backwards, "upper hull", &lower);
        plane.mark_all(&upper, "done");
        // Each chain ends where the other starts: drop the repeats.
        hull = lower[..lower.len() - 1].to_vec();
        hull.extend_from_slice(&upper[..upper.len() - 1]);
        plane.path("lower hull", &[], false, None);
        plane.path("upper hull", &[], false, None);
    }
    plane.path("sorted order", &[], false, None);
    plane.path("hull", &corners(plane, &hull), true, "done");
    t.set("corners", hull.len());
    hull
}

pub fn run(input: &Json, t: &Tracer) {
    let mut plane = t.plane("plane", &input["plane"]);
    let mut points = Vec::new();
    for point in input["points"].as_array() {
        let label = name(points.len());
        points.push(plane.add_with(point[0].as_f64(), point[1].as_f64(), label.as_str(), "dot"));
    }
    monotone_chain(&plane, t, &points);
}
