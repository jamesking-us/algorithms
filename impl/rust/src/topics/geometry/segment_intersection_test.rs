//! Do two line segments intersect? Four orientation tests, and a special case for points on one line.

use algoviz::prelude::*;

/// Which way the walk a -> b -> c turns: 1 left (counter-clockwise), -1 right, 0 not at all.
/// It is the sign of a cross product: twice the signed area of the triangle a, b, c.
fn orientation(plane: &TracedPlane, t: &Tracer, triple: &str, a: usize, b: usize, c: usize) -> i64 {
    plane.pair(b, c);
    let abx = plane.x(b) - plane.x(a);
    let aby = plane.y(b) - plane.y(a);
    let acx = plane.x(c) - plane.x(a);
    let acy = plane.y(c) - plane.y(a);
    let turn = abx * acy - aby * acx;
    let sign = if turn > 0.0 {
        1
    } else if turn < 0.0 {
        -1
    } else {
        0
    };
    t.set(
        triple,
        if sign > 0 {
            "left turn"
        } else if sign < 0 {
            "right turn"
        } else {
            "collinear"
        },
    );
    sign
}

/// Given that c is on the line through a and b: is it on the segment, between a and b?
fn on_segment(plane: &TracedPlane, a: usize, b: usize, c: usize) -> bool {
    let x = plane.x(c);
    let y = plane.y(c);
    let within_x = plane.x(a).min(plane.x(b)) <= x && x <= plane.x(a).max(plane.x(b));
    let within_y = plane.y(a).min(plane.y(b)) <= y && y <= plane.y(a).max(plane.y(b));
    within_x && within_y
}

/// Do the segments pq and rs have at least one point in common?
fn segments_intersect(plane: &TracedPlane, t: &Tracer, p: usize, q: usize, r: usize, s: usize) -> bool {
    let pqr = orientation(plane, t, "PQR", p, q, r);
    let pqs = orientation(plane, t, "PQS", p, q, s);
    let rsp = orientation(plane, t, "RSP", r, s, p);
    let rsq = orientation(plane, t, "RSQ", r, s, q);

    // The general case: each segment has its two ends strictly on opposite sides of the other's line.
    if pqr * pqs < 0 && rsp * rsq < 0 {
        t.note("R and S are on opposite sides of PQ, and P and Q on opposite sides of RS: the segments cross");
        return true;
    }
    // The special cases: an end on the other segment's line counts only if it is on the segment itself.
    if pqr == 0 && on_segment(plane, p, q, r) {
        t.note("R is on the line PQ and between P and Q: the segments intersect");
        return true;
    }
    if pqs == 0 && on_segment(plane, p, q, s) {
        t.note("S is on the line PQ and between P and Q: the segments intersect");
        return true;
    }
    if rsp == 0 && on_segment(plane, r, s, p) {
        t.note("P is on the line RS and between R and S: the segments intersect");
        return true;
    }
    if rsq == 0 && on_segment(plane, r, s, q) {
        t.note("Q is on the line RS and between R and S: the segments intersect");
        return true;
    }
    t.note("Neither segment crosses the other or has an end on it: the segments do not intersect");
    false
}

pub fn run(input: &Json, t: &Tracer) {
    let mut plane = t.plane("plane", &input["plane"]);
    let mut number = 0;
    for pair in input["pairs"].as_array() {
        number += 1;
        t.set("case", pair["case"].as_str());
        let ends = &pair["points"];
        let p = plane.add_with(ends[0][0].as_f64(), ends[0][1].as_f64(), "P", "dot");
        let q = plane.add_with(ends[1][0].as_f64(), ends[1][1].as_f64(), "Q", "dot");
        let r = plane.add_with(ends[2][0].as_f64(), ends[2][1].as_f64(), "R", "dot");
        let s = plane.add_with(ends[3][0].as_f64(), ends[3][1].as_f64(), "S", "dot");
        let first = [(plane.x(p), plane.y(p)), (plane.x(q), plane.y(q))];
        let second = [(plane.x(r), plane.y(r)), (plane.x(s), plane.y(s))];
        let pq = format!("segment PQ of pair {number}");
        let rs = format!("segment RS of pair {number}");
        plane.path(&pq, &first, false, None);
        plane.path(&rs, &second, false, None);
        let verdict = if segments_intersect(&plane, t, p, q, r, s) { "done" } else { "rejected" };
        plane.path(&pq, &first, false, verdict);
        plane.path(&rs, &second, false, verdict);
    }
}
