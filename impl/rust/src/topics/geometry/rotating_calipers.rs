//! Rotating calipers: the diameter of a convex polygon, from its antipodal pairs of corners.

use algoviz::prelude::*;

const REACH: f64 = 64.0; // how many edge lengths a caliper line runs each way: far past the picture

/// Point names: A, B, ..., Z, then A1, B1, ...
fn name(i: usize) -> String {
    let letter = ((b'A' + (i % 26) as u8) as char).to_string();
    if i < 26 { letter } else { format!("{letter}{}", i / 26) }
}

/// Twice the signed area of the triangle o, a, b: positive when b is left of the line o -> a.
/// For a fixed o and a it grows with b's distance from that line, so it compares distances
/// without a square root.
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

/// Finds the two corners of a convex polygon that are farthest apart.
struct Calipers<'a> {
    plane: &'a TracedPlane,
    t: &'a Tracer,
    best: f64, // the largest squared distance measured so far
    pair: Option<(usize, usize)>,
    measured: i64,
}

impl<'a> Calipers<'a> {
    fn new(plane: &'a TracedPlane, t: &'a Tracer) -> Calipers<'a> {
        Calipers { plane, t, best: -1.0, pair: None, measured: 0 }
    }

    /// The corners 0 .. n-1 must be in counter-clockwise order, with no three on one line.
    fn diameter(&mut self, n: usize) -> Option<(usize, usize)> {
        if n == 2 {
            self.measure(0, 1);
        }
        if n <= 2 {
            return self.pair;
        }
        let plane = self.plane;
        let mut j = 2; // the first corner past the edge from 0 to 1
        plane.mark(j, "active");
        for i in 0..n {
            let k = (i + 1) % n;
            // One caliper lies along the edge i -> k. Turn the other round to the corner farthest
            // from that edge: the next corner is farther exactly when its triangle is larger.
            self.caliper("caliper", i, i, k);
            self.caliper("opposite caliper", j, i, k);
            while cross(plane, i, k, (j + 1) % n) > cross(plane, i, k, j) {
                plane.mark(j, "idle");
                j = (j + 1) % n;
                plane.mark(j, "active");
                self.caliper("opposite caliper", j, i, k);
            }
            // j is antipodal to both ends of the edge: the two calipers touch them.
            self.measure(i, j);
            self.measure(k, j);
        }
        plane.mark(j, "idle");
        plane.path("caliper", &[], false, None);
        plane.path("opposite caliper", &[], false, None);
        self.pair
    }

    /// Measure one antipodal pair, and remember it if it is the farthest so far.
    fn measure(&mut self, a: usize, b: usize) {
        let plane = self.plane;
        plane.pair(a, b);
        let squared = distance2(plane, a, b);
        self.measured += 1;
        self.t.set("pairs measured", self.measured);
        if squared > self.best {
            self.best = squared;
            self.pair = Some((a, b));
            plane.path("farthest pair", &[(plane.x(a), plane.y(a)), (plane.x(b), plane.y(b))], false, "path");
            self.t.set("best d²", squared);
        }
    }

    /// Draw a line through point `through`, parallel to the edge from i to j.
    fn caliper(&self, label: &str, through: usize, i: usize, j: usize) {
        let plane = self.plane;
        let dx = plane.x(j) - plane.x(i);
        let dy = plane.y(j) - plane.y(i);
        let x = plane.x(through);
        let y = plane.y(through);
        plane.path(label, &[(x - REACH * dx, y - REACH * dy), (x + REACH * dx, y + REACH * dy)], false, "pivot");
    }
}

pub fn run(input: &Json, t: &Tracer) {
    let mut plane = t.plane("plane", &input["plane"]);
    let mut outline = Vec::new();
    for corner in input["polygon"].as_array() {
        let label = name(outline.len());
        plane.add_with(corner[0].as_f64(), corner[1].as_f64(), label.as_str(), "dot");
        outline.push((corner[0].as_f64(), corner[1].as_f64()));
    }
    plane.path("polygon", &outline, true, None);
    let mut calipers = Calipers::new(&plane, t);
    if let Some((a, b)) = calipers.diameter(outline.len()) {
        plane.mark_all(&[a, b], "path");
    }
}
