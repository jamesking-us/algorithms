//! Monte Carlo estimation: estimate pi by throwing random points at a square and counting how many land inside a quarter circle.

use algoviz::prelude::*;

/// Points along the arc of radius 1 from (1, 0) to (0, 1), for drawing it.
fn quarter_circle(segments: i64) -> Vec<(f64, f64)> {
    let mut arc = Vec::new();
    for k in 0..=segments {
        let angle = fmath::PI / 2.0 * k as f64 / segments as f64;
        arc.push((fmath::cos(angle), fmath::sin(angle)));
    }
    arc
}

/// Return an estimate of pi from `count` random points in the unit square.
/// The quarter circle covers pi/4 of the square, so that is the share of points expected inside it.
fn estimate_pi(plane: &mut TracedPlane, chart: &TracedPlot, t: &Tracer, count: i64, prng: &mut Prng) -> f64 {
    let mut inside = 0;
    let mut estimate = 0.0;
    for thrown in 1..=count {
        let x = prng.next_double();
        let y = prng.next_double();
        let point = plane.add(x, y);
        if x * x + y * y <= 1.0 {
            inside += 1;
            plane.group(point, 0);
        } else {
            plane.group(point, 1);
        }
        estimate = 4.0 * inside as f64 / thrown as f64;
        chart.add("estimate", thrown, estimate);
    }
    t.set("points", count);
    t.set("inside", inside);
    t.set("estimate", estimate);
    estimate
}

pub fn run(input: &Json, t: &Tracer) {
    let points = input["points"].as_i64();
    let mut plane = t.plane("square", &input["plane"]);
    plane.path("quarter circle", &quarter_circle(32), false, None);
    let chart = t.plot("running estimate", &["estimate", "pi"], "points", "estimate");
    chart.add("pi", 0, fmath::PI); // the true value, drawn as a level line to compare against
    chart.add("pi", points, fmath::PI);
    let mut prng = Prng::new(input["seed"].as_u64());
    estimate_pi(&mut plane, &chart, t, points, &mut prng);
}
