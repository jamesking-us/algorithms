//! Isolation forest: cut the plane at random until every point stands alone; the points that are cut off soonest are the anomalies.
//!
//! Each tree picks a coordinate at random and a cut at random between the smallest and largest value of that
//! coordinate, splits the points in two, and carries on in each half. A point far from the rest is likely to be
//! separated by one of the first cuts; a point in a dense cluster needs many. The number of cuts it takes, the
//! path length, averaged over several trees and compared with what a random point of a sample this size would
//! need, gives the anomaly score 2^-(average / c(n)): near 1 for anomalies, near 1/2 or below for ordinary points.

use algoviz::prelude::*;

const EULER: f64 = 0.5772156649015329;
const LN2: f64 = std::f64::consts::LN_2;

/// c(n): the average path length of an unsuccessful search in a binary search tree of n points.
fn average_path(n: usize) -> f64 {
    if n <= 1 {
        return 0.0;
    }
    let harmonic = fmath::log(n as f64 - 1.0) + EULER;
    2.0 * harmonic - 2.0 * (n as f64 - 1.0) / n as f64
}

/// A region of the plane: x_lo, x_hi, y_lo, y_hi.
type Box = [f64; 4];

struct Forest<'a> {
    plane: &'a TracedPlane,
    lengths: &'a mut TracedGrid,
    points: &'a [usize],
    prng: Prng,
    max_depth: i64,
    cuts: usize, // cuts drawn in the current tree
}

impl Forest<'_> {
    /// Isolate the points `members` (indices into the data) inside the box.
    fn grow(&mut self, tree: usize, members: &[usize], bounds: &Box, depth: i64) {
        if members.len() == 1 || depth == self.max_depth {
            self.leaf(tree, members, depth);
            return;
        }
        let mut lo = [0.0; 2];
        let mut hi = [0.0; 2];
        for axis in 0..2 {
            lo[axis] = self.coordinate(members[0], axis);
            hi[axis] = lo[axis];
            for &i in members {
                let value = self.coordinate(i, axis);
                if value < lo[axis] {
                    lo[axis] = value;
                }
                if hi[axis] < value {
                    hi[axis] = value;
                }
            }
        }
        if lo[0] == hi[0] && lo[1] == hi[1] {
            self.leaf(tree, members, depth); // identical points: no cut can separate them
            return;
        }
        let mut axis = self.prng.next_int(2usize);
        if lo[axis] == hi[axis] {
            axis = 1 - axis; // every point has the same value here: cut the other way
        }
        let cut = lo[axis] + self.prng.next_double() * (hi[axis] - lo[axis]);
        self.draw(axis, cut, bounds);
        let mut left = Vec::new();
        let mut right = Vec::new();
        for &i in members {
            if self.coordinate(i, axis) < cut {
                left.push(i);
            } else {
                right.push(i);
            }
        }
        let mut left_box = *bounds;
        let mut right_box = *bounds;
        left_box[2 * axis + 1] = cut;
        right_box[2 * axis] = cut;
        if !left.is_empty() {
            self.grow(tree, &left, &left_box, depth + 1);
        }
        if !right.is_empty() {
            self.grow(tree, &right, &right_box, depth + 1);
        }
    }

    /// Remove the cuts of the tree just finished.
    fn clear(&mut self) {
        for k in 1..=self.cuts {
            self.plane.path(&format!("cut {k}"), &[], false, None);
        }
        self.cuts = 0;
    }

    fn coordinate(&self, i: usize, axis: usize) -> f64 {
        let p = self.points[i];
        if axis == 0 { self.plane.x(p) } else { self.plane.y(p) }
    }

    /// Show the cut as a segment across the box it splits.
    fn draw(&mut self, axis: usize, cut: f64, bounds: &Box) {
        self.cuts += 1;
        let ends = if axis == 0 { [(cut, bounds[2]), (cut, bounds[3])] } else { [(bounds[0], cut), (bounds[1], cut)] };
        self.plane.path(&format!("cut {}", self.cuts), &ends, false, None);
    }

    /// The points that reached this leaf: their path length is the depth, plus c(size) if several remain.
    fn leaf(&mut self, tree: usize, members: &[usize], depth: i64) {
        let length = depth as f64 + average_path(members.len());
        for &i in members {
            self.plane.probe(self.points[i]);
            self.lengths.set_real(i, tree, length);
        }
    }
}

/// Grow the trees, then score every point from its average path length. Returns the scores.
#[allow(clippy::too_many_arguments)]
fn isolation_forest(
    plane: &TracedPlane,
    lengths: &mut TracedGrid,
    t: &Tracer,
    points: &[usize],
    trees: usize,
    seed: u64,
    max_depth: i64,
    threshold: f64,
) -> Vec<f64> {
    let n = points.len();
    let whole = [plane.x_min(), plane.x_max(), plane.y_min(), plane.y_max()];
    let everyone: Vec<usize> = (0..n).collect();
    {
        let mut forest = Forest { plane, lengths: &mut *lengths, points, prng: Prng::new(seed), max_depth, cuts: 0 };
        for tree in 0..trees {
            t.set("tree", tree + 1);
            if tree > 0 {
                forest.clear();
            }
            forest.grow(tree, &everyone, &whole, 0);
        }
    }
    let norm = average_path(n);
    t.set("c(n)", norm);
    let mut scores = Vec::new();
    for i in 0..n {
        let mut total = 0.0;
        for tree in 0..trees {
            total += lengths.real_value(i, tree);
        }
        let mean = total / trees as f64;
        lengths.set_real(i, trees, mean);
        let score = if norm > 0.0 { fmath::exp(-mean / norm * LN2) } else { 0.5 };
        lengths.set_real(i, trees + 1, score);
        scores.push(score);
        if score > threshold {
            plane.mark(points[i], "target");
            lengths.mark(i, trees + 1, "target");
        }
    }
    scores
}

pub fn run(input: &Json, t: &Tracer) {
    t.legend("target", "Anomaly");
    let mut plane = t.plane("data", &input["plane"]);
    let mut names: Vec<String> = Vec::new();
    let mut points = Vec::new();
    for item in input["points"].as_array() {
        names.push(((b'A' + names.len() as u8) as char).to_string());
        points.push(plane.add_with(item[0].as_f64(), item[1].as_f64(), names[names.len() - 1].as_str(), "dot"));
    }
    let trees = input["trees"].as_usize();
    let mut columns: Vec<String> = (0..trees).map(|k| format!("tree {}", k + 1)).collect();
    columns.push("mean".to_string());
    columns.push("score".to_string());
    let mut lengths = t.table("path lengths", &names, &columns);
    isolation_forest(
        &plane,
        &mut lengths,
        t,
        &points,
        trees,
        input["seed"].as_u64(),
        input["max_depth"].as_i64(),
        input["threshold"].as_f64(),
    );
}
