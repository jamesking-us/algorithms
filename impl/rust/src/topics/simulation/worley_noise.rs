//! Worley noise (cellular noise): the distance from each point to the nearest of a few random feature points.
//!
//! Scatter feature points at random. The noise at a point p is built from F1(p), the distance to the nearest feature
//! point, and F2(p), the distance to the second nearest. F1 is 0 at every feature point and rises away from it, like
//! cells seen under a microscope; F2 - F1 is 0 exactly where two features are equally near, so it draws the borders
//! between the cells (the Voronoi diagram) and is large in their middles. Distances are Euclidean, computed with the
//! exact-everywhere `fmath`, or Manhattan (|dx| + |dy|), which makes the cells diamond-cornered.

use algoviz::prelude::*;

type Features = Vec<(f64, f64)>;

/// How far apart two points are that differ by (dx, dy).
fn distance(metric: &str, dx: f64, dy: f64) -> f64 {
    if metric == "manhattan" {
        return dx.abs() + dy.abs();
    }
    let squared = dx * dx + dy * dy;
    if squared == 0.0 {
        return 0.0;
    }
    fmath::exp(0.5 * fmath::log(squared)) // the square root, the same in every language
}

/// The nearest and second-nearest features to (x, y) and their distances F1 and F2.
struct Nearest {
    first: Option<usize>,
    second: Option<usize>,
    f1: f64,
    f2: f64,
}

/// Ties go to the feature listed first. With a single feature there is no second: it is none and F2 is F1.
fn two_nearest(features: &Features, metric: &str, x: f64, y: f64) -> Nearest {
    let mut near = Nearest { first: None, second: None, f1: 0.0, f2: 0.0 };
    for (k, &(fx, fy)) in features.iter().enumerate() {
        let d = distance(metric, x - fx, y - fy);
        if near.first.is_none() || d < near.f1 {
            near.second = near.first;
            near.f2 = near.f1;
            near.first = Some(k);
            near.f1 = d;
        } else if near.second.is_none() || d < near.f2 {
            near.second = Some(k);
            near.f2 = d;
        }
    }
    if near.second.is_none() {
        near.f2 = near.f1;
    }
    near
}

/// F1 or F2 - F1 at (x, y).
fn noise(features: &Features, metric: &str, pattern: &str, x: f64, y: f64) -> f64 {
    let near = two_nearest(features, metric, x, y);
    if pattern == "F1" { near.f1 } else { near.f2 - near.f1 }
}

/// Fill the table with the noise at the centre of every unit square, moving a probe over the plane and joining it to
/// the features it measures from, then colour the whole plane with the noise.
fn worley(
    plane: &mut TracedPlane,
    table: &mut TracedGrid,
    features: &Features,
    metric: &str,
    pattern: &str,
    size: i64,
) {
    let probe = plane.add_with(0.5, 0.5, "sample", "diamond");
    for r in 0..size {
        let y = (size - r) as f64 - 0.5; // the table's top row is the top of the plane
        for c in 0..size {
            let x = c as f64 + 0.5;
            plane.move_to(probe, x, y);
            let near = two_nearest(features, metric, x, y);
            plane.pair(probe, near.first.unwrap());
            if pattern == "F1" {
                table.set_real(r, c, near.f1);
            } else {
                if let Some(second) = near.second {
                    plane.pair(probe, second);
                }
                table.set_real(r, c, near.f2 - near.f1);
            }
        }
    }
    plane.remove(probe);
    plane.set_field(4 * size + 1, 4 * size + 1, |x, y| noise(features, metric, pattern, x, y), false);
}

pub fn run(input: &Json, t: &Tracer) {
    let size = input["size"].as_i64();
    let mut prng = Prng::new(input["seed"].as_i64() as u64);
    let mut plane = t.plane(
        "noise",
        &Json::object(vec![
            ("x_min", Json::from(0)),
            ("x_max", Json::from(size)),
            ("y_min", Json::from(0)),
            ("y_max", Json::from(size)),
        ]),
    );
    let mut features = Features::new();
    let count = input["features"].as_i64();
    for k in 0..count {
        let x = size as f64 * prng.next_double();
        let y = size as f64 * prng.next_double();
        features.push((x, y));
        plane.add_with(x, y, format!("f{k}").as_str(), "dot");
    }
    let mut rows = Vec::new();
    let mut cols = Vec::new();
    for k in 0..size {
        rows.push(format!("{}.5", size - 1 - k));
        cols.push(format!("{k}.5"));
    }
    let mut table = t.table("samples", &rows, &cols);
    let metric = input["metric"].as_str();
    let pattern = input["pattern"].as_str();
    t.set("pattern", pattern);
    t.set("metric", metric);
    worley(&mut plane, &mut table, &features, metric, pattern, size);
}
