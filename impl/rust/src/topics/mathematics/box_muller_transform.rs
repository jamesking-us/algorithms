//! Box-Muller transform: turn two independent uniform random numbers into two independent normal ones.
//!
//! Read the uniform pair (u1, u2) as a point in polar form: the angle is 2π·u2, a uniform direction, and
//! the radius is sqrt(−2 ln u1). That radius makes the squared distance from the origin exponentially
//! distributed, which is exactly how far a pair of independent standard normal numbers lies from (0, 0).

use algoviz::prelude::*;

const LOWEST: f64 = -3.0; // the histogram counts samples from -3 to 3 in bins of width 0.5
const WIDTH: f64 = 0.5;

/// Two independent standard normal numbers from two uniform ones, u1 in (0, 1] and u2 in [0, 1).
fn box_muller(u1: f64, u2: f64) -> (f64, f64) {
    let radius = (-2.0 * fmath::log(u1)).sqrt();
    let angle = 2.0 * fmath::PI * u2;
    (radius * fmath::cos(angle), radius * fmath::sin(angle))
}

/// Add z to its bin. Return false if it lies outside the bins.
fn count(histogram: &mut TracedArray, z: f64) -> bool {
    let position = ((z - LOWEST) / WIDTH).floor() as i64;
    if position < 0 || position >= histogram.size() as i64 {
        return false;
    }
    histogram.set(position, histogram.peek(position) + 1);
    true
}

/// Draw `pairs` uniform pairs, transform each and count the results. Return the normal numbers in order.
fn sample(
    pairs: i64,
    prng: &mut Prng,
    uniform: &mut TracedPlane,
    normal: &mut TracedPlane,
    histogram: &mut TracedArray,
    t: &Tracer,
) -> Vec<f64> {
    let mut values = Vec::new();
    let mut outside = 0;
    for _ in 0..pairs {
        let u1 = 1.0 - prng.next_double(); // next_double is in [0, 1); log needs u1 > 0
        let u2 = prng.next_double();
        let quarter = (u2 * 4.0).floor() as i64; // which quarter turn the angle falls in, shown as a colour on both planes
        let before = uniform.add(u1, u2);
        uniform.group(before, quarter);
        let (z0, z1) = box_muller(u1, u2);
        let after = normal.add(z0, z1);
        normal.group(after, quarter);
        for z in [z0, z1] {
            values.push(z);
            if !count(histogram, z) {
                outside += 1;
            }
        }
    }
    let mut total = 0.0;
    for &z in &values {
        total += z;
    }
    let mean = total / values.len() as f64;
    let mut spread = 0.0;
    for &z in &values {
        spread += (z - mean) * (z - mean);
    }
    t.set("samples", values.len());
    t.set("mean", mean);
    t.set("variance", spread / values.len() as f64);
    t.set("outside the bins", outside);
    values
}

pub fn run(input: &Json, t: &Tracer) {
    let mut uniform = t.plane(
        "uniform pairs",
        &Json::object(vec![
            ("x_min", Json::from(0)),
            ("x_max", Json::from(1)),
            ("y_min", Json::from(0)),
            ("y_max", Json::from(1)),
            ("x_label", Json::from("u1")),
            ("y_label", Json::from("u2")),
        ]),
    );
    let mut normal = t.plane(
        "normal pairs",
        &Json::object(vec![
            ("x_min", Json::from(-3.5)),
            ("x_max", Json::from(3.5)),
            ("y_min", Json::from(-3.5)),
            ("y_max", Json::from(3.5)),
            ("x_label", Json::from("z0")),
            ("y_label", Json::from("z1")),
        ]),
    );
    let mut histogram = t.array("histogram", vec![0; 12]);
    let mut prng = Prng::new(input["seed"].as_u64());
    sample(input["pairs"].as_i64(), &mut prng, &mut uniform, &mut normal, &mut histogram, t);
}
