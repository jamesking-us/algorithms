//! Jarvis march (gift wrapping): the convex hull of a set of points, found one corner at a time.

use algoviz::prelude::*;

/// Point names: A, B, ..., Z, then A1, B1, ...
fn name(i: usize) -> String {
    let letter = ((b'A' + (i % 26) as u8) as char).to_string();
    if i < 26 { letter } else { format!("{letter}{}", i / 26) }
}

/// Twice the signed area of the triangle o, a, b. Positive when b lies to the left of the line from
/// o through a, negative when it lies to the right, zero when the three points lie on one line.
fn cross(plane: &TracedPlane, o: usize, a: usize, b: usize) -> f64 {
    let ax = plane.x(a) - plane.x(o);
    let ay = plane.y(a) - plane.y(o);
    let bx = plane.x(b) - plane.x(o);
    let by = plane.y(b) - plane.y(o);
    ax * by - ay * bx
}

/// The squared distance between two points: enough to tell which of two is farther.
fn distance2(plane: &TracedPlane, a: usize, b: usize) -> f64 {
    let dx = plane.x(b) - plane.x(a);
    let dy = plane.y(b) - plane.y(a);
    dx * dx + dy * dy
}

/// The leftmost point, and the lowest of those if several are equally far left. It is always a corner.
fn leftmost(plane: &TracedPlane, points: &[usize]) -> usize {
    let mut best = points[0];
    for &p in points {
        if plane.x(p) < plane.x(best) || (plane.x(p) == plane.x(best) && plane.y(p) < plane.y(best)) {
            best = p;
        }
    }
    best
}

/// The two ends of the segment from a to b, for drawing it.
fn edge(plane: &TracedPlane, a: usize, b: usize) -> [(f64, f64); 2] {
    [(plane.x(a), plane.y(a)), (plane.x(b), plane.y(b))]
}

/// Return the corners of the convex hull, counter-clockwise from the leftmost point.
/// The points must be distinct.
fn jarvis_march(plane: &TracedPlane, t: &Tracer, points: &[usize]) -> Vec<usize> {
    let start = leftmost(plane, points);
    let mut hull = vec![start];
    plane.mark(start, "done");
    plane.path("hull", &[(plane.x(start), plane.y(start))], false, "done");
    let mut tests = 0;
    let mut current = start;
    while points.len() > 1 {
        // Guess any other point, then let every point to the right of the guessed edge replace the guess.
        let mut candidate = if points[0] != current { points[0] } else { points[1] };
        plane.path("candidate edge", &edge(plane, current, candidate), false, "active");
        for &q in points {
            if q == current || q == candidate {
                continue;
            }
            plane.pair(candidate, q);
            let turn = cross(plane, current, candidate, q);
            tests += 1;
            // On the same line the farther point wins: the nearer one is on the edge, not a corner.
            let farther = distance2(plane, current, q) > distance2(plane, current, candidate);
            if turn < 0.0 || (turn == 0.0 && farther) {
                candidate = q;
                plane.path("candidate edge", &edge(plane, current, candidate), false, "active");
            }
        }
        // Nothing lies to the right of this edge, so it is an edge of the hull.
        t.set("turn tests", tests);
        plane.extend("hull", plane.x(candidate), plane.y(candidate));
        if candidate == start {
            break; // wrapped all the way round
        }
        hull.push(candidate);
        plane.mark(candidate, "done");
        current = candidate;
    }
    plane.path("candidate edge", &[], false, None);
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
    jarvis_march(&plane, t, &points);
}
