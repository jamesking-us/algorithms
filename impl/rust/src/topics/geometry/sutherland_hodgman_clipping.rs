//! Sutherland-Hodgman polygon clipping: cut a polygon down to the part inside a convex window.
//!
//! Clip against one edge of the window at a time. Each pass walks round the polygon and keeps the
//! part on the inner side of that one line: a vertex inside is kept, and where an edge crosses the
//! line a new vertex is made at the crossing. The output of one pass is the input of the next.

use algoviz::prelude::*;

const FAR: f64 = 100.0; // how far to extend a window edge each way, to draw the whole line it lies on

type Positions = Vec<(f64, f64)>;

/// Positive when p is left of the directed line a -> b, negative when right, zero when on it.
fn cross((ax, ay): (f64, f64), (bx, by): (f64, f64), px: f64, py: f64) -> f64 {
    (bx - ax) * (py - ay) - (by - ay) * (px - ax)
}

/// The polygon's vertices by name, for the variables panel.
fn names(labels: &[String], polygon: &[usize]) -> String {
    if polygon.is_empty() {
        return "(empty)".to_string();
    }
    let mut text = String::new();
    for &p in polygon {
        if !text.is_empty() {
            text += " ";
        }
        text += &labels[p];
    }
    text
}

fn positions(plane: &TracedPlane, polygon: &[usize]) -> Positions {
    polygon.iter().map(|&p| (plane.x(p), plane.y(p))).collect()
}

/// Add point p to the end of this pass's output, and to the line drawn through it.
fn keep(plane: &TracedPlane, t: &Tracer, labels: &[String], output: &mut Vec<usize>, p: usize) {
    output.push(p);
    if output.len() == 1 {
        plane.path("output", &[(plane.x(p), plane.y(p))], false, "tree");
    } else {
        plane.extend("output", plane.x(p), plane.y(p));
    }
    t.set("output", names(labels, output));
}

/// Keep the part of the polygon left of the line a -> b. Returns the new polygon's vertices.
/// `labels` names every point so far; the first `corners` are the polygon's own corners and the
/// rest are crossings, numbered from 1.
fn clip_pass(
    plane: &mut TracedPlane,
    t: &Tracer,
    labels: &mut Vec<String>,
    corners: usize,
    polygon: &[usize],
    (a, b): ((f64, f64), (f64, f64)),
) -> Vec<usize> {
    let mut output = Vec::new();
    let mut s = polygon[polygon.len() - 1];
    for &e in polygon {
        plane.pair(s, e);
        let s_side = cross(a, b, plane.x(s), plane.y(s));
        let e_side = cross(a, b, plane.x(e), plane.y(e));
        if (s_side >= 0.0) != (e_side >= 0.0) {
            // The edge s -> e crosses the line: make a vertex where it does.
            let x = plane.x(s) + (plane.x(e) - plane.x(s)) * s_side / (s_side - e_side);
            let y = plane.y(s) + (plane.y(e) - plane.y(s)) * s_side / (s_side - e_side);
            labels.push((labels.len() - corners + 1).to_string());
            let crossing = plane.add_with(x, y, labels[labels.len() - 1].as_str(), "diamond");
            keep(plane, t, labels, &mut output, crossing);
        }
        if e_side >= 0.0 {
            // e is inside, or on the line: keep it
            plane.mark(e, "done");
            keep(plane, t, labels, &mut output, e);
        } else {
            plane.mark(e, "rejected");
        }
        s = e;
    }
    output
}

/// Clip the polygon against each edge of the convex window, given counter-clockwise. Returns what is left.
fn sutherland_hodgman(
    plane: &mut TracedPlane,
    t: &Tracer,
    labels: &mut Vec<String>,
    mut polygon: Vec<usize>,
    window: &Positions,
) -> Vec<usize> {
    let corners = labels.len();
    for i in 0..window.len() {
        let (ax, ay) = window[i];
        let (bx, by) = window[(i + 1) % window.len()];
        let far_a = (ax - FAR * (bx - ax), ay - FAR * (by - ay));
        let far_b = (bx + FAR * (bx - ax), by + FAR * (by - ay));
        plane.path("clip line", &[far_a, far_b], false, "pivot");
        t.set("input", names(labels, &polygon));
        t.set("output", names(labels, &[]));
        polygon = clip_pass(plane, t, labels, corners, &polygon, ((ax, ay), (bx, by)));
        plane.path("output", &[], false, None);
        if polygon.is_empty() {
            plane.path("polygon", &[], false, None);
            t.note("Nothing is left: the polygon and the window do not overlap.");
            break;
        }
        plane.path("polygon", &positions(plane, &polygon), true, "active");
    }
    plane.path("clip line", &[], false, None);
    if !polygon.is_empty() {
        plane.path("polygon", &positions(plane, &polygon), true, "done");
    }
    polygon
}

pub fn run(input: &Json, t: &Tracer) {
    t.legend("target", "Window");
    t.legend("pivot", "Clip line");
    t.legend("active", "Polygon");
    t.legend("tree", "Output of this pass");
    t.legend("done", "Inside");
    t.legend("rejected", "Outside");
    let mut plane = t.plane("plane", &input["plane"]);
    let mut window = Positions::new();
    for corner in input["window"].as_array() {
        window.push((corner[0].as_f64(), corner[1].as_f64()));
    }
    plane.path("window", &window, true, "target");
    let mut labels: Vec<String> = Vec::new();
    let mut polygon = Vec::new();
    for corner in input["polygon"].as_array() {
        labels.push(((b'A' + labels.len() as u8) as char).to_string());
        polygon.push(plane.add_with(corner[0].as_f64(), corner[1].as_f64(), labels[labels.len() - 1].as_str(), "dot"));
    }
    plane.path("polygon", &positions(&plane, &polygon), true, "active");
    sutherland_hodgman(&mut plane, t, &mut labels, polygon, &window);
}
