//! The shoelace formula: the signed area of a polygon from the cross products of its corners.

use algoviz::prelude::*;

/// Point names: A, B, ..., Z, then A1, B1, ...
fn name(i: usize) -> String {
    let letter = ((b'A' + (i % 26) as u8) as char).to_string();
    if i < 26 { letter } else { format!("{letter}{}", i / 26) }
}

/// Return twice the signed area of the polygon with corners (xs[i], ys[i]), listed in order.
/// Positive when the corners run counter-clockwise, negative when they run clockwise. Each edge
/// adds x * next y - next x * y: twice the signed area of the triangle from the origin to that edge.
fn shoelace(plane: &TracedPlane, t: &Tracer, table: &mut TracedGrid, xs: &[i64], ys: &[i64]) -> i64 {
    let n = xs.len();
    let mut total = 0;
    for i in 0..n {
        let j = (i + 1) % n;
        plane.pair(i, j);
        let down = xs[i] * ys[j]; // one lace of the shoe: x times the next y
        let up = xs[j] * ys[i]; // the other lace: the next x times y
        let term = down - up;
        total += term;
        // The triangle from the origin to this edge counts with a plus when the edge goes
        // counter-clockwise around the origin, and with a minus when it goes clockwise.
        let triangle = [(0.0, 0.0), (xs[i] as f64, ys[i] as f64), (xs[j] as f64, ys[j] as f64)];
        plane.path("triangle", &triangle, true, if term >= 0 { "done" } else { "rejected" });
        table.set(i, 2, down);
        table.set(i, 3, up);
        table.set(i, 4, term);
        table.set(i, 5, total);
        t.set("twice the area", total);
    }
    plane.path("triangle", &[], false, None);
    total
}

pub fn run(input: &Json, t: &Tracer) {
    t.legend("done", "Adds area");
    t.legend("rejected", "Takes area away");
    let mut plane = t.plane("plane", &input["plane"]);
    let mut xs = Vec::new();
    let mut ys = Vec::new();
    for corner in input["polygon"].as_array() {
        xs.push(corner[0].as_i64());
        ys.push(corner[1].as_i64());
    }
    let names: Vec<String> = (0..xs.len()).map(name).collect();
    for i in 0..xs.len() {
        plane.add_with(xs[i], ys[i], names[i].as_str(), "dot");
    }
    plane.add_with(0, 0, "O", "diamond");
    let mut outline = Vec::new();
    for i in 0..xs.len() {
        outline.push((xs[i] as f64, ys[i] as f64));
    }
    plane.path("polygon", &outline, true, None);
    let mut table = t.table("terms", &names, &["x", "y", "x × next y", "next x × y", "term", "sum"]);
    for i in 0..xs.len() {
        table.set(i, 0, xs[i]);
        table.set(i, 1, ys[i]);
    }
    let total = shoelace(&plane, t, &mut table, &xs, &ys);
    // Half the sum is the area, and its sign says which way round the corners go.
    t.set("area", total.abs() as f64 / 2.0);
    t.set(
        "orientation",
        if total > 0 {
            "counter-clockwise"
        } else if total < 0 {
            "clockwise"
        } else {
            "none: no area"
        },
    );
}
