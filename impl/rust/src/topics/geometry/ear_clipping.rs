//! Ear clipping: triangulate a simple polygon by cutting off one ear at a time.

use algoviz::prelude::*;

type Triangle = [usize; 3];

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

/// The shoelace formula: positive when the corners run counter-clockwise.
fn twice_area(plane: &TracedPlane, corners: &[usize]) -> f64 {
    let mut total = 0.0;
    for i in 0..corners.len() {
        let a = corners[i];
        let b = corners[(i + 1) % corners.len()];
        total += plane.x(a) * plane.y(b) - plane.x(b) * plane.y(a);
    }
    total
}

/// Is p inside the counter-clockwise triangle a, b, c, or on its boundary?
fn in_triangle(plane: &TracedPlane, a: usize, b: usize, c: usize, p: usize) -> bool {
    cross(plane, a, b, p) >= 0.0 && cross(plane, b, c, p) >= 0.0 && cross(plane, c, a, p) >= 0.0
}

/// Where the points are, for drawing a line through them.
fn corners(plane: &TracedPlane, points: &[usize]) -> Vec<(f64, f64)> {
    points.iter().map(|&p| (plane.x(p), plane.y(p))).collect()
}

/// Can the corner polygon[k] be cut off, along the diagonal between its two neighbours?
fn is_ear(plane: &TracedPlane, t: &Tracer, polygon: &[usize], k: usize) -> bool {
    let m = polygon.len();
    let a = polygon[(k + m - 1) % m];
    let b = polygon[k];
    let c = polygon[(k + 1) % m];
    plane.path("candidate", &corners(plane, &[a, b, c]), true, "active");
    // The polygon must turn left at b, or the triangle lies outside it.
    if cross(plane, a, b, c) <= 0.0 {
        t.set("test", format!("{} is a reflex corner", name(b)));
        return false;
    }
    // No other corner may lie in the triangle. Only a reflex corner can, so only those are tested.
    for i in 0..m {
        let v = polygon[i];
        if v == a || v == b || v == c {
            continue;
        }
        let before = polygon[(i + m - 1) % m];
        let after = polygon[(i + 1) % m];
        if cross(plane, before, v, after) > 0.0 {
            continue; // convex
        }
        plane.pair(b, v);
        if in_triangle(plane, a, b, c, v) {
            t.set("test", format!("{} is inside", name(v)));
            return false;
        }
    }
    t.set("test", format!("{} is an ear", name(b)));
    true
}

/// Return n - 2 triangles that cover the simple polygon with corners 0 .. n-1, in order.
fn ear_clipping(plane: &TracedPlane, t: &Tracer, n: usize) -> Vec<Triangle> {
    let mut polygon: Vec<usize> = (0..n).collect();
    if twice_area(plane, &polygon) < 0.0 {
        polygon.reverse();
        t.note("The corners run clockwise: walk them the other way, so that the inside is on the left");
    }
    let mut triangles = Vec::new();
    let mut k = 0;
    let mut misses = 0; // corners tested since the last ear; a simple polygon always has an ear
    while polygon.len() > 3 && misses < polygon.len() {
        let m = polygon.len();
        plane.mark(polygon[k], "active");
        if is_ear(plane, t, &polygon, k) {
            let a = polygon[(k + m - 1) % m];
            let b = polygon[k];
            let c = polygon[(k + 1) % m];
            triangles.push([a, b, c]);
            plane.path(
                &format!("triangle {}{}{}", name(a), name(b), name(c)),
                &corners(plane, &[a, b, c]),
                true,
                "done",
            );
            plane.mark(b, "done");
            polygon.remove(k);
            plane.path("polygon", &corners(plane, &polygon), true, None);
            t.set("triangles", triangles.len());
            k %= polygon.len(); // go on with the corner after the ear
            misses = 0;
        } else {
            plane.mark(polygon[k], "idle");
            k = (k + 1) % m;
            misses += 1;
        }
    }
    plane.path("candidate", &[], false, None);
    if polygon.len() == 3 {
        let a = polygon[0];
        let b = polygon[1];
        let c = polygon[2];
        triangles.push([a, b, c]);
        plane.path(&format!("triangle {}{}{}", name(a), name(b), name(c)), &corners(plane, &polygon), true, "done");
        t.set("triangles", triangles.len());
    }
    triangles
}

pub fn run(input: &Json, t: &Tracer) {
    t.legend("done", "Clipped");
    let mut plane = t.plane("plane", &input["plane"]);
    let mut all = Vec::new();
    for corner in input["polygon"].as_array() {
        let label = name(all.len());
        all.push(plane.add_with(corner[0].as_f64(), corner[1].as_f64(), label.as_str(), "dot"));
    }
    let n = all.len();
    plane.path("polygon", &corners(&plane, &all), true, None);
    ear_clipping(&plane, t, n);
    plane.path("polygon", &corners(&plane, &all), true, None);
}
