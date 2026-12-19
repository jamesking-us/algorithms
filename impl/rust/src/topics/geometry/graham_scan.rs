//! Graham scan: the convex hull of a set of points, by sorting them around a pivot and scanning.

use std::cmp::Ordering;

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

/// The squared distance between two points: enough to tell which of two is nearer.
fn distance2(plane: &TracedPlane, a: usize, b: usize) -> f64 {
    let dx = plane.x(b) - plane.x(a);
    let dy = plane.y(b) - plane.y(a);
    dx * dx + dy * dy
}

/// The lowest point, and the leftmost of those if several are equally low. It is always a corner.
fn lowest(plane: &TracedPlane, points: &[usize]) -> usize {
    let mut best = points[0];
    for &p in points {
        if plane.y(p) < plane.y(best) || (plane.y(p) == plane.y(best) && plane.x(p) < plane.x(best)) {
            best = p;
        }
    }
    best
}

/// Order two points by the direction in which the pivot sees them, counter-clockwise: Less when
/// a comes first. No angle is computed: a comes first exactly when pivot -> a -> b turns left.
fn by_angle(plane: &TracedPlane, pivot: usize, a: usize, b: usize) -> Ordering {
    let turn = cross(plane, pivot, a, b);
    if turn != 0.0 {
        return if turn > 0.0 { Ordering::Less } else { Ordering::Greater };
    }
    // The same direction: the nearer one first, so that the scan meets the farther one later.
    let near = distance2(plane, pivot, a);
    let far = distance2(plane, pivot, b);
    if near != far {
        return if near < far { Ordering::Less } else { Ordering::Greater };
    }
    a.cmp(&b)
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

/// Return the corners of the convex hull, counter-clockwise from the lowest point.
fn graham_scan(plane: &TracedPlane, t: &Tracer, points: &[usize]) -> Vec<usize> {
    let pivot = lowest(plane, points);
    plane.mark(pivot, "pivot");
    let mut order = vec![pivot];
    for &p in points {
        if p != pivot {
            order.push(p);
        }
    }
    order[1..].sort_by(|&a, &b| by_angle(plane, pivot, a, b));
    plane.path("sorted order", &corners(plane, &order), true, None);

    let mut hull = vec![pivot]; // a stack: the last element is the top
    plane.path("hull", &corners(plane, &hull), false, "active");
    for &p in &order[1..] {
        // While the walk does not turn left at the top of the stack, the top is not a corner: pop it.
        while hull.len() >= 2 && !turns_left(plane, t, hull[hull.len() - 2], hull[hull.len() - 1], p) {
            plane.mark(hull[hull.len() - 1], "rejected");
            hull.pop();
            plane.path("hull", &corners(plane, &hull), false, "active");
        }
        hull.push(p);
        plane.extend("hull", plane.x(p), plane.y(p));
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
    graham_scan(&plane, t, &points);
}
