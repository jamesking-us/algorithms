//! The skyline problem by divide and conquer: outline each half of the buildings, then merge the two outlines.
//!
//! A skyline is a list of key points (x, height): from x on, until the next key point, the outline
//! is at that height. It always ends at height 0.

use algoviz::prelude::*;

type KeyPoint = (i64, i64); // (x, height)
type Building = Vec<i64>; // left, right, height

/// Draw a skyline as a staircase: up or down at each key point, then flat to the next one.
fn draw(plane: &TracedPlane, name: &str, key_points: &[KeyPoint], state: &str) {
    let mut steps = Vec::new();
    let mut height = 0;
    for &(x, h) in key_points {
        steps.push((x as f64, height as f64));
        steps.push((x as f64, h as f64));
        height = h;
    }
    plane.path(name, &steps, false, state);
}

/// Computes the outline of a row of rectangular buildings and draws each merge on the plane.
struct Skyline<'a> {
    plane: &'a TracedPlane,
    t: &'a Tracer,
    buildings: &'a [Building],
}

impl Skyline<'_> {
    /// The skyline of buildings lo..hi.
    fn outline(&self, lo: usize, hi: usize) -> Vec<KeyPoint> {
        self.t.enter("skyline", &[("lo", lo.into()), ("hi", hi.into())]);
        let result = if lo == hi {
            let b = &self.buildings[lo];
            vec![(b[0], b[2]), (b[1], 0)] // one building: up at its left wall, down at its right
        } else {
            let mid = (lo + hi) / 2;
            let first = self.outline(lo, mid);
            let second = self.outline(mid + 1, hi);
            self.merge(&first, &second)
        };
        self.t.exit();
        result
    }

    /// Sweep both skylines from left to right. At each key point the outline is the taller of the two.
    fn merge(&self, first: &[KeyPoint], second: &[KeyPoint]) -> Vec<KeyPoint> {
        let plane = self.plane;
        draw(plane, "left skyline", first, "frontier");
        draw(plane, "right skyline", second, "pivot");
        plane.path("merged", &[], false, None);
        let mut merged: Vec<KeyPoint> = Vec::new();
        let mut first_height = 0; // the height of each skyline just right of the sweep line
        let mut second_height = 0;
        let mut i = 0;
        let mut j = 0;
        while i < first.len() || j < second.len() {
            // The next key point of either skyline; at a shared x, both move on together.
            let x;
            if j == second.len() || (i < first.len() && first[i].0 < second[j].0) {
                x = first[i].0;
                first_height = first[i].1;
                i += 1;
            } else if i == first.len() || second[j].0 < first[i].0 {
                x = second[j].0;
                second_height = second[j].1;
                j += 1;
            } else {
                x = first[i].0;
                first_height = first[i].1;
                second_height = second[j].1;
                i += 1;
                j += 1;
            }
            plane.path("sweep", &[(x as f64, plane.y_min()), (x as f64, plane.y_max())], false, "active");
            let height = first_height.max(second_height);
            self.t.set("left height", first_height);
            self.t.set("right height", second_height);
            if merged.last().is_none_or(|last| last.1 != height) {
                // The outline changes height here: a new key point.
                let before = merged.last().map_or(0, |last| last.1);
                merged.push((x, height));
                plane.extend("merged", x, before);
                plane.extend("merged", x, height);
            }
        }
        plane.path("sweep", &[], false, None);
        merged
    }
}

/// Return the key points of the outline of the buildings, each given as [left, right, height].
fn skyline(plane: &TracedPlane, t: &Tracer, buildings: &[Building]) -> Vec<KeyPoint> {
    for (k, building) in buildings.iter().enumerate() {
        let left = building[0] as f64;
        let right = building[1] as f64;
        let height = building[2] as f64;
        plane.path(
            &format!("building {k}"),
            &[(left, 0.0), (right, 0.0), (right, height), (left, height)],
            true,
            "rejected",
        );
    }
    if buildings.is_empty() {
        return Vec::new();
    }
    let sky = Skyline { plane, t, buildings };
    let result = sky.outline(0, buildings.len() - 1);
    plane.path("left skyline", &[], false, None);
    plane.path("right skyline", &[], false, None);
    plane.path("merged", &[], false, None);
    draw(plane, "skyline", &result, "path");
    t.set("key points", result.len());
    result
}

pub fn run(input: &Json, t: &Tracer) {
    let plane = t.plane("city", &input["plane"]);
    let buildings: Vec<Building> = input["buildings"].as_array().iter().map(|b| b.as_i64_vec()).collect();
    skyline(&plane, t, &buildings);
}
