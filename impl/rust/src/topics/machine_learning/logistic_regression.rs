//! Logistic regression: learn a line between two classes, and how sure to be, by gradient descent on log loss.

use algoviz::prelude::*;

/// The average of -log(probability the model gave to the right class).
fn log_loss(xs: &[f64], ys: &[f64], labels: &[i64], w1: f64, w2: f64, b: f64) -> f64 {
    let mut total = 0.0;
    for i in 0..xs.len() {
        let z = w1 * xs[i] + w2 * ys[i] + b;
        let margin = if labels[i] == 1 { z } else { -z };
        // -log(sigmoid(margin)), written so that a confident wrong answer cannot ask for log(0).
        total += fmath::log(1.0 + fmath::exp(-margin));
    }
    total / xs.len() as f64
}

/// How many points are on the wrong side of the line where the probability is one half.
fn mistakes(xs: &[f64], ys: &[f64], labels: &[i64], w1: f64, w2: f64, b: f64) -> i64 {
    let mut wrong = 0;
    for i in 0..xs.len() {
        let predicted = if w1 * xs[i] + w2 * ys[i] + b > 0.0 { 1 } else { 0 };
        if predicted != labels[i] {
            wrong += 1;
        }
    }
    wrong
}

/// Two points on the line w1·x + w2·y + b = 0, on opposite edges of the plane. None if there is no line.
fn boundary(plane: &TracedPlane, w1: f64, w2: f64, b: f64) -> Vec<(f64, f64)> {
    if w1 == 0.0 && w2 == 0.0 {
        return Vec::new();
    }
    if w2.abs() >= w1.abs() {
        // closer to horizontal: one end on the left edge, one on the right
        return vec![(plane.x_min(), -(w1 * plane.x_min() + b) / w2), (plane.x_max(), -(w1 * plane.x_max() + b) / w2)];
    }
    vec![(-(w2 * plane.y_min() + b) / w1, plane.y_min()), (-(w2 * plane.y_max() + b) / w1, plane.y_max())]
}

/// Start with no line and take one step downhill on the loss per epoch. Return w1, w2 and b.
#[allow(clippy::too_many_arguments)]
fn logistic_regression(
    plane: &TracedPlane,
    chart: &TracedPlot,
    t: &Tracer,
    xs: &[f64],
    ys: &[f64],
    labels: &[i64],
    rate: f64,
    epochs: i64,
) -> (f64, f64, f64) {
    let n = xs.len() as f64;
    let mut w1 = 0.0;
    let mut w2 = 0.0;
    let mut b = 0.0;
    let mut wrong = mistakes(xs, ys, labels, w1, w2, b);
    t.set("mistakes", wrong);
    chart.add("loss", 0, log_loss(xs, ys, labels, w1, w2, b));
    for epoch in 1..=epochs {
        // The slope of the loss: each point pulls in proportion to how wrong its probability is.
        let mut slope1 = 0.0;
        let mut slope2 = 0.0;
        let mut slope_b = 0.0;
        for i in 0..xs.len() {
            let error = fmath::sigmoid(w1 * xs[i] + w2 * ys[i] + b) - labels[i] as f64;
            slope1 += error * xs[i];
            slope2 += error * ys[i];
            slope_b += error;
        }
        w1 -= rate * slope1 / n;
        w2 -= rate * slope2 / n;
        b -= rate * slope_b / n;
        plane.path("boundary", &boundary(plane, w1, w2, b), false, None);
        let still_wrong = mistakes(xs, ys, labels, w1, w2, b);
        if still_wrong != wrong {
            wrong = still_wrong;
            t.set("mistakes", wrong);
        }
        chart.add("loss", epoch, log_loss(xs, ys, labels, w1, w2, b));
    }
    (w1, w2, b)
}

pub fn run(input: &Json, t: &Tracer) {
    let mut plane = t.plane("data", &input["plane"]);
    let mut xs = Vec::new();
    let mut ys = Vec::new();
    let mut labels = Vec::new();
    for item in input["points"].as_array() {
        let label = item[2].as_i64();
        let point = plane.add(item[0].as_f64(), item[1].as_f64());
        plane.group(point, label);
        xs.push(item[0].as_f64());
        ys.push(item[1].as_f64());
        labels.push(label);
    }
    let chart = t.plot("loss", &["loss"], "epoch", "log loss");
    logistic_regression(
        &plane,
        &chart,
        t,
        &xs,
        &ys,
        &labels,
        input["learning_rate"].as_f64(),
        input["epochs"].as_i64(),
    );
}
