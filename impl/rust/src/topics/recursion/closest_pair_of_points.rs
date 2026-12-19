//! Closest pair of points by divide and conquer: split with a line, solve each side, check a strip.

use algoviz::prelude::*;

/// A square root by Newton's iteration, used only to draw the strip at its true width. The search
/// itself never needs one. It is written out, with a fixed number of steps, so that all four
/// languages of this site compute exactly the same number.
fn square_root(value: f64) -> f64 {
    if value <= 0.0 {
        return 0.0;
    }
    let mut root = (value + 1.0) / 2.0; // never below the true root
    for _ in 0..40 {
        root = (root + value / root) / 2.0;
    }
    root
}

/// Merge two lists of points that are each in order of y, as merge sort does.
fn merge_by_y(plane: &TracedPlane, low: &[usize], high: &[usize]) -> Vec<usize> {
    let mut merged = Vec::new();
    let mut i = 0;
    let mut j = 0;
    while i < low.len() && j < high.len() {
        if plane.y(high[j]) < plane.y(low[i]) {
            merged.push(high[j]);
            j += 1;
        } else {
            merged.push(low[i]);
            i += 1;
        }
    }
    merged.extend_from_slice(&low[i..]);
    merged.extend_from_slice(&high[j..]);
    merged
}

/// Finds the two points of a plane that are nearest to each other.
///
/// The points are numbered from left to right, so points lo..hi are a vertical slab of the plane.
/// Distances are kept squared: the smaller of two squares belongs to the smaller of two distances,
/// so no square root is needed to compare them.
struct ClosestPair<'a> {
    plane: &'a TracedPlane,
    t: &'a Tracer,
    best: f64,                    // the smallest squared distance measured so far
    pair: Option<(usize, usize)>, // the two points that are that far apart
}

impl<'a> ClosestPair<'a> {
    fn new(plane: &'a TracedPlane, t: &'a Tracer) -> ClosestPair<'a> {
        ClosestPair { plane, t, best: f64::INFINITY, pair: None }
    }

    /// Find the closest pair among points lo..hi. Return those points in order of y.
    fn solve(&mut self, lo: usize, hi: usize) -> Vec<usize> {
        let plane = self.plane;
        self.t.enter("closest", &[("lo", lo.into()), ("hi", hi.into())]);
        if hi - lo < 3 {
            // Two or three points: measure every pair.
            for a in lo..=hi {
                for b in a + 1..=hi {
                    self.measure(a, b);
                }
            }
            let mut by_y: Vec<usize> = (lo..=hi).collect();
            by_y.sort_by(|&a, &b| plane.y(a).partial_cmp(&plane.y(b)).unwrap());
            self.t.exit();
            return by_y;
        }

        // Divide: a vertical line between the two middle points.
        let mid = (lo + hi) / 2;
        let line = (plane.x(mid) + plane.x(mid + 1)) / 2.0;
        self.draw_line(line);
        let left = self.solve(lo, mid);
        let right = self.solve(mid + 1, hi);
        let by_y = merge_by_y(plane, &left, &right);

        // Combine: a closer pair with one point on each side lies within the best distance of the line.
        self.draw_line(line);
        let reach = square_root(self.best);
        self.draw_strip((line - reach).max(plane.x(lo)), (line + reach).min(plane.x(hi)));
        let mut strip = Vec::new();
        for &p in &by_y {
            if (plane.x(p) - line) * (plane.x(p) - line) < self.best {
                strip.push(p);
            }
        }
        if strip.len() >= 2 {
            plane.mark_all(&strip, "active");
            for i in 0..strip.len() {
                // Going up the strip, stop at the first point too far above: the rest are farther still.
                for j in i + 1..strip.len() {
                    let rise = plane.y(strip[j]) - plane.y(strip[i]);
                    if rise * rise >= self.best {
                        break;
                    }
                    self.measure(strip[i], strip[j]);
                }
            }
            plane.mark_all(&strip, "idle");
        }
        self.t.exit();
        by_y
    }

    /// Measure one pair, and remember it if it is the closest so far.
    fn measure(&mut self, a: usize, b: usize) {
        let plane = self.plane;
        plane.pair(a, b);
        let dx = plane.x(b) - plane.x(a);
        let dy = plane.y(b) - plane.y(a);
        let squared = dx * dx + dy * dy;
        if squared < self.best {
            self.best = squared;
            self.pair = Some((a, b));
            plane.path("closest pair", &[(plane.x(a), plane.y(a)), (plane.x(b), plane.y(b))], false, "path");
            self.t.set("best squared distance", squared);
        }
    }

    /// Show the vertical line that divides the slab being solved.
    fn draw_line(&self, x: f64) {
        self.plane.path("dividing line", &[(x, self.plane.y_min()), (x, self.plane.y_max())], false, "pivot");
    }

    /// Show the strip around the dividing line as a box from the bottom of the plane to the top.
    fn draw_strip(&self, west: f64, east: f64) {
        let low = self.plane.y_min();
        let high = self.plane.y_max();
        self.plane.path("strip", &[(west, low), (east, low), (east, high), (west, high)], true, "frontier");
    }
}

/// Return the closest two of the points 0..count-1, which must be numbered from left to right.
fn closest_pair(plane: &TracedPlane, t: &Tracer, count: usize) -> Option<(usize, usize)> {
    let mut search = ClosestPair::new(plane, t);
    if count >= 2 {
        search.solve(0, count - 1);
        plane.path("dividing line", &[], false, None);
        plane.path("strip", &[], false, None);
        let (a, b) = search.pair.unwrap();
        plane.mark(a, "path");
        plane.mark(b, "path");
    }
    search.pair
}

pub fn run(input: &Json, t: &Tracer) {
    let mut plane = t.plane("plane", &input["plane"]);
    // Sort by x first (by y where x is equal), so that a range of point numbers is a vertical slab.
    let mut points: Vec<(f64, f64)> =
        input["points"].as_array().iter().map(|point| (point[0].as_f64(), point[1].as_f64())).collect();
    points.sort_by(|a, b| a.partial_cmp(b).unwrap());
    for (i, &(x, y)) in points.iter().enumerate() {
        plane.add_with(x, y, i.to_string().as_str(), "dot");
    }
    t.note("Points are numbered left to right. Distances are compared squared, so no square root is needed");
    closest_pair(&plane, t, points.len());
}
