//! Quickhull: the convex hull by divide and conquer, splitting at the point farthest from a line.

use algoviz::prelude::*;

/// Point names: A, B, ..., Z, then A1, B1, ...
fn name(i: usize) -> String {
    let letter = ((b'A' + (i % 26) as u8) as char).to_string();
    if i < 26 { letter } else { format!("{letter}{}", i / 26) }
}

/// Twice the signed area of the triangle o, a, b. Positive when b lies to the left of the line
/// from o through a, negative when it lies to the right, zero when the three points lie on one line.
fn cross(plane: &TracedPlane, o: usize, a: usize, b: usize) -> f64 {
    let ax = plane.x(a) - plane.x(o);
    let ay = plane.y(a) - plane.y(o);
    let bx = plane.x(b) - plane.x(o);
    let by = plane.y(b) - plane.y(o);
    ax * by - ay * bx
}

/// How far r lies in the direction from p to q, times the length of pq: a dot product.
fn along(plane: &TracedPlane, p: usize, q: usize, r: usize) -> f64 {
    (plane.x(r) - plane.x(p)) * (plane.x(q) - plane.x(p)) + (plane.y(r) - plane.y(p)) * (plane.y(q) - plane.y(p))
}

/// The points strictly to the right of the line from p to q.
fn right_of(plane: &TracedPlane, p: usize, q: usize, points: &[usize]) -> Vec<usize> {
    let mut right = Vec::new();
    for &r in points {
        if cross(plane, p, q, r) < 0.0 {
            right.push(r);
        }
    }
    right
}

/// Where the points are, for drawing a line through them.
fn corners(plane: &TracedPlane, points: &[usize]) -> Vec<(f64, f64)> {
    points.iter().map(|&p| (plane.x(p), plane.y(p))).collect()
}

/// Builds the hull as a counter-clockwise list of corners, inserting each new corner where it belongs.
struct Quickhull<'a> {
    plane: &'a TracedPlane,
    t: &'a Tracer,
    hull: Vec<usize>,
    discarded: usize,
}

impl Quickhull<'_> {
    /// Find the corners between p and q. `outside` holds the points right of p -> q, beyond the hull so far.
    fn find(&mut self, p: usize, q: usize, outside: &[usize]) {
        if outside.is_empty() {
            return; // p -> q is an edge of the hull
        }
        let plane = self.plane;
        self.t.enter("find", &[("p", name(p).into()), ("q", name(q).into())]);
        plane.path("dividing line", &corners(plane, &[p, q]), false, "pivot");
        // The point farthest from the line. The cross product is its distance times |pq|, so no
        // square root is needed. On a tie, the one nearer p: a corner, not a point between two.
        let mut far = outside[0];
        for &r in &outside[1..] {
            plane.pair(far, r);
            let gain = cross(plane, q, p, r) - cross(plane, q, p, far);
            if gain > 0.0 || (gain == 0.0 && along(plane, p, q, r) < along(plane, p, q, far)) {
                far = r;
            }
        }
        plane.mark(far, "done");
        let at = self.hull.iter().position(|&h| h == p).unwrap();
        self.hull.insert(at + 1, far);
        plane.path("hull", &corners(plane, &self.hull), true, "active");

        // Nothing inside the triangle p, far, q can be a corner. Everything else lies beyond one
        // of its two outer sides, and is searched from that side.
        plane.path("triangle", &corners(plane, &[p, far, q]), true, "frontier");
        let first = right_of(plane, p, far, outside);
        let second = right_of(plane, far, q, outside);
        let mut inside = Vec::new();
        for &r in outside {
            if r != far && !first.contains(&r) && !second.contains(&r) {
                inside.push(r);
            }
        }
        if !inside.is_empty() {
            plane.mark_all(&inside, "rejected");
            self.discarded += inside.len();
            self.t.set("discarded", self.discarded);
        }
        plane.path("triangle", &[], false, None);
        self.find(p, far, &first);
        self.find(far, q, &second);
        self.t.exit();
    }
}

/// Return the corners of the convex hull, counter-clockwise from the leftmost point.
/// The points must be distinct.
fn quickhull(plane: &TracedPlane, t: &Tracer, points: &[usize]) -> Vec<usize> {
    // The leftmost and the rightmost point (the lowest and the highest on a tie) are corners.
    let mut a = points[0];
    let mut b = points[0];
    for &p in points {
        if plane.x(p) < plane.x(a) || (plane.x(p) == plane.x(a) && plane.y(p) < plane.y(a)) {
            a = p;
        }
        if plane.x(p) > plane.x(b) || (plane.x(p) == plane.x(b) && plane.y(p) > plane.y(b)) {
            b = p;
        }
    }
    let mut search = Quickhull { plane, t, hull: vec![a], discarded: 0 };
    plane.mark(a, "done");
    if b != a {
        search.hull.push(b);
        plane.mark(b, "done");
        plane.path("hull", &corners(plane, &search.hull), true, "active");
        // The line from a to b splits the rest: below it, then above it on the way back.
        let below = right_of(plane, a, b, points);
        let above = right_of(plane, b, a, points);
        let mut between = Vec::new();
        for &r in points {
            if r != a && r != b && !below.contains(&r) && !above.contains(&r) {
                between.push(r);
            }
        }
        if !between.is_empty() {
            plane.mark_all(&between, "rejected"); // on the line itself, between two corners
            search.discarded = between.len();
            t.set("discarded", search.discarded);
        }
        search.find(a, b, &below);
        search.find(b, a, &above);
        plane.path("dividing line", &[], false, None);
    }
    plane.path("hull", &corners(plane, &search.hull), true, "done");
    t.set("corners", search.hull.len());
    search.hull
}

pub fn run(input: &Json, t: &Tracer) {
    let mut plane = t.plane("plane", &input["plane"]);
    let mut points = Vec::new();
    for point in input["points"].as_array() {
        let label = name(points.len());
        points.push(plane.add_with(point[0].as_f64(), point[1].as_f64(), label.as_str(), "dot"));
    }
    quickhull(&plane, t, &points);
}
