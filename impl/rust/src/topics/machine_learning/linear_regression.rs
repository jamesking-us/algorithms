//! Linear regression: fit the line y = w·x + b to points by gradient descent on the mean squared error.

use algoviz::prelude::*;

/// The average of the squared vertical distances from the points to the line.
fn mean_squared_error(xs: &[f64], ys: &[f64], w: f64, b: f64) -> f64 {
    let mut total = 0.0;
    for i in 0..xs.len() {
        let residual = (w * xs[i] + b) - ys[i];
        total += residual * residual;
    }
    total / xs.len() as f64
}

/// How fast the error grows as w grows, and as b grows.
fn gradient(xs: &[f64], ys: &[f64], w: f64, b: f64) -> (f64, f64) {
    let mut sum_w = 0.0;
    let mut sum_b = 0.0;
    for i in 0..xs.len() {
        let residual = (w * xs[i] + b) - ys[i];
        sum_w += residual * xs[i];
        sum_b += residual;
    }
    let n = xs.len() as f64;
    (2.0 * sum_w / n, 2.0 * sum_b / n)
}

/// The least-squares line worked out directly: w = covariance(x, y) / variance(x).
fn closed_form(xs: &[f64], ys: &[f64]) -> (f64, f64) {
    let n = xs.len() as f64;
    let mut sum_x = 0.0;
    let mut sum_y = 0.0;
    for i in 0..xs.len() {
        sum_x += xs[i];
        sum_y += ys[i];
    }
    let mean_x = sum_x / n;
    let mean_y = sum_y / n;
    let mut lowest = xs[0];
    let mut highest = xs[0];
    for &x in xs {
        if x < lowest {
            lowest = x;
        }
        if x > highest {
            highest = x;
        }
    }
    if lowest == highest {
        return (0.0, mean_y); // every x is the same: no slope can be measured, so take the flat line
    }
    let mut covariance = 0.0;
    let mut variance = 0.0;
    for i in 0..xs.len() {
        covariance += (xs[i] - mean_x) * (ys[i] - mean_y);
        variance += (xs[i] - mean_x) * (xs[i] - mean_x);
    }
    let w = covariance / variance;
    (w, mean_y - w * mean_x)
}

/// The two ends of y = w·x + b at the left and right edges of the plane.
fn line(plane: &TracedPlane, w: f64, b: f64) -> Vec<(f64, f64)> {
    vec![(plane.x_min(), w * plane.x_min() + b), (plane.x_max(), w * plane.x_max() + b)]
}

/// Start from a flat line and take `steps` steps downhill on the error. Return w and b.
fn linear_regression(
    plane: &TracedPlane,
    chart: &TracedPlot,
    t: &Tracer,
    xs: &[f64],
    ys: &[f64],
    rate: f64,
    steps: i64,
) -> (f64, f64) {
    let mut w = 0.0;
    let mut b = 0.0;
    plane.path("fit", &line(plane, w, b), false, None);
    chart.add("error", 0, mean_squared_error(xs, ys, w, b));
    for step in 1..=steps {
        let (slope_w, slope_b) = gradient(xs, ys, w, b);
        w -= rate * slope_w;
        b -= rate * slope_b;
        plane.path("fit", &line(plane, w, b), false, None);
        t.set("w", w);
        t.set("b", b);
        chart.add("error", step, mean_squared_error(xs, ys, w, b));
    }
    (w, b)
}

pub fn run(input: &Json, t: &Tracer) {
    let mut plane = t.plane("data", &input["plane"]);
    let mut xs = Vec::new();
    let mut ys = Vec::new();
    for point in input["points"].as_array() {
        xs.push(point[0].as_f64());
        ys.push(point[1].as_f64());
    }
    for i in 0..xs.len() {
        plane.add(xs[i], ys[i]);
    }
    let chart = t.plot("error", &["error"], "step", "mean squared error");
    linear_regression(&plane, &chart, t, &xs, &ys, input["learning_rate"].as_f64(), input["steps"].as_i64());
    if input["compare"].as_bool() {
        let (exact_w, exact_b) = closed_form(&xs, &ys);
        plane.path("exact", &line(&plane, exact_w, exact_b), false, "path");
        t.set("exact w", exact_w);
        t.set("exact b", exact_b);
        t.note("The exact line is the least-squares answer worked out directly: compare its w and b with the fit");
    }
}
