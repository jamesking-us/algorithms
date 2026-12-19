//! Gradient boosting: fit a one-split tree to what the model still gets wrong, add a fraction of it, and repeat.

use algoviz::prelude::*;

type Line = Vec<(f64, f64)>;

/// A regression tree with one split: `left` for x below the threshold, `right` from it on.
#[derive(Clone, Copy)]
struct Stump {
    threshold: f64,
    left: f64,
    right: f64,
}

impl Stump {
    fn predict(&self, x: f64) -> f64 {
        if x < self.threshold { self.left } else { self.right }
    }
}

/// The values sorted, each once.
fn distinct(xs: &[f64]) -> Vec<f64> {
    let mut values = xs.to_vec();
    values.sort_by(|a, b| a.partial_cmp(b).unwrap());
    values.dedup();
    values
}

/// The stump with the smallest squared error on the targets. None if every x is the same.
///
/// Each side predicts the mean of its targets. A threshold is tried halfway between each two
/// neighbouring x values; of equally good ones the first wins.
fn fit_stump(xs: &[f64], targets: &[f64]) -> Option<Stump> {
    let values = distinct(xs);
    let mut best: Option<Stump> = None;
    let mut best_error = 0.0;
    for k in 0..values.len().saturating_sub(1) {
        let threshold = (values[k] + values[k + 1]) / 2.0;
        let mut left_sum = 0.0;
        let mut left_count = 0;
        let mut right_sum = 0.0;
        let mut right_count = 0;
        for i in 0..xs.len() {
            if xs[i] < threshold {
                left_sum += targets[i];
                left_count += 1;
            } else {
                right_sum += targets[i];
                right_count += 1;
            }
        }
        let stump = Stump { threshold, left: left_sum / left_count as f64, right: right_sum / right_count as f64 };
        let mut error = 0.0;
        for i in 0..xs.len() {
            let miss = targets[i] - stump.predict(xs[i]);
            error += miss * miss;
        }
        if best.is_none() || error < best_error {
            best = Some(stump);
            best_error = error;
        }
    }
    best
}

/// What the boosted model predicts at x: the starting constant plus a fraction of every stump, in order.
fn model_value(base: f64, rate: f64, stumps: &[Stump], x: f64) -> f64 {
    let mut value = base;
    for stump in stumps {
        value += rate * stump.predict(x);
    }
    value
}

/// The model as a staircase across the plane: flat between thresholds, a step at each one.
fn model_line(plane: &TracedPlane, base: f64, rate: f64, stumps: &[Stump]) -> Line {
    let thresholds: Vec<f64> = stumps.iter().map(|stump| stump.threshold).collect();
    let thresholds = distinct(&thresholds);
    let mut line = Line::new();
    let mut start = plane.x_min();
    for threshold in thresholds {
        let value = model_value(base, rate, stumps, start);
        line.push((start, value));
        line.push((threshold, value));
        start = threshold;
    }
    let value = model_value(base, rate, stumps, start);
    line.push((start, value));
    line.push((plane.x_max(), value));
    line
}

fn stump_line(plane: &TracedPlane, stump: &Stump) -> Line {
    vec![
        (plane.x_min(), stump.left),
        (stump.threshold, stump.left),
        (stump.threshold, stump.right),
        (plane.x_max(), stump.right),
    ]
}

fn mean_squared_error(residuals: &[f64]) -> f64 {
    let mut total = 0.0;
    for r in residuals {
        total += r * r;
    }
    total / residuals.len() as f64
}

/// Boost stumps for squared error. Return the starting constant and the stumps, in the order they were added.
#[allow(clippy::too_many_arguments)]
fn gradient_boosting(
    data: &mut TracedPlane,
    errors: &mut TracedPlane,
    chart: &TracedPlot,
    t: &Tracer,
    xs: &[f64],
    ys: &[f64],
    rate: f64,
    rounds: i64,
) -> (f64, Vec<Stump>) {
    // Start from the best constant: the mean.
    let mut base = 0.0;
    for y in ys {
        base += y;
    }
    base /= ys.len() as f64;
    let mut stumps: Vec<Stump> = Vec::new();
    data.path("model", &model_line(data, base, rate, &stumps), false, "path");

    // For squared error the negative gradient is the residual: what is still left to explain.
    let mut predictions = vec![base; xs.len()];
    let mut residuals = Vec::new();
    let mut points = Vec::new();
    for i in 0..xs.len() {
        residuals.push(ys[i] - base);
        points.push(errors.add(xs[i], residuals[i]));
    }
    chart.add("error", 0, mean_squared_error(&residuals));

    for round in 1..=rounds {
        t.set("round", round);
        let Some(stump) = fit_stump(xs, &residuals) else {
            t.note("Every point has the same x, so no stump can split them: the mean is already the best model");
            break;
        };
        errors.path("stump", &stump_line(errors, &stump), false, "active");
        t.set("threshold", stump.threshold);
        stumps.push(stump);
        // Add a fraction of the stump to the model; every residual shrinks by that much of the stump.
        for i in 0..xs.len() {
            predictions[i] += rate * stump.predict(xs[i]);
            residuals[i] = ys[i] - predictions[i];
            errors.move_to(points[i], xs[i], residuals[i]);
        }
        data.path("model", &model_line(data, base, rate, &stumps), false, "path");
        chart.add("error", round, mean_squared_error(&residuals));
    }
    (base, stumps)
}

pub fn run(input: &Json, t: &Tracer) {
    t.legend("path", "Model");
    t.legend("active", "Stump");
    let mut data = t.plane("data", &input["plane"]);
    let mut xs = Vec::new();
    let mut ys = Vec::new();
    for point in input["points"].as_array() {
        data.add(point[0].as_f64(), point[1].as_f64());
        xs.push(point[0].as_f64());
        ys.push(point[1].as_f64());
    }
    let mut errors = t.plane("residuals", &input["residual_plane"]);
    let chart = t.plot("error", &["error"], "round", "mean squared error");
    let rate = input["learning_rate"].as_f64();
    t.set("learning rate", rate);
    gradient_boosting(&mut data, &mut errors, &chart, t, &xs, &ys, rate, input["rounds"].as_i64());
}
