//! Stochastic gradient descent: fit a line by stepping on the slope of a few random points at a time, beside
//! full-batch descent.

use algoviz::prelude::*;

/// The average squared vertical distance from the points to the line y = w·x + b, over all the data.
fn mean_squared_error(xs: &[f64], ys: &[f64], w: f64, b: f64) -> f64 {
    let mut total = 0.0;
    for i in 0..xs.len() {
        let residual = (w * xs[i] + b) - ys[i];
        total += residual * residual;
    }
    total / xs.len() as f64
}

/// The slope of the mean squared error over the points in `batch` only: an estimate of the full slope.
fn gradient(xs: &[f64], ys: &[f64], batch: &[usize], w: f64, b: f64) -> (f64, f64) {
    let mut sum_w = 0.0;
    let mut sum_b = 0.0;
    for &i in batch {
        let residual = (w * xs[i] + b) - ys[i];
        sum_w += residual * xs[i];
        sum_b += residual;
    }
    let count = batch.len() as f64;
    (2.0 * sum_w / count, 2.0 * sum_b / count)
}

/// The two ends of y = w·x + b at the left and right edges of the plane.
fn line(plane: &TracedPlane, w: f64, b: f64) -> [(f64, f64); 2] {
    [(plane.x_min(), w * plane.x_min() + b), (plane.x_max(), w * plane.x_max() + b)]
}

/// How the fits are trained.
struct Training {
    rate: f64,
    decay: f64,
    batch_size: usize,
    epochs: i64,
}

/// Train both fits for `epochs` passes over the data.
fn train(
    plane: &TracedPlane,
    chart: &TracedPlot,
    t: &Tracer,
    xs: &[f64],
    ys: &[f64],
    training: &Training,
    prng: &mut Prng,
) {
    let n = xs.len();
    let every: Vec<usize> = (0..n).collect();
    let mut w = 0.0; // the minibatch fit
    let mut b = 0.0;
    let mut full_w = 0.0; // the full-batch fit
    let mut full_b = 0.0;
    plane.path("minibatch fit", &line(plane, w, b), false, "tree");
    plane.path("full-batch fit", &line(plane, full_w, full_b), false, "active");
    let start_error = mean_squared_error(xs, ys, w, b);
    chart.add("minibatch", 0, start_error);
    chart.add("full batch", 0, start_error);
    let mut updates = 0;

    for epoch in 0..training.epochs {
        t.set("epoch", epoch + 1);
        let step = training.rate / (1.0 + training.decay * epoch as f64); // the learning rate, shrinking each epoch if decay > 0
        t.set("rate", step);
        // A fresh random order each epoch; consecutive slices of it are the batches.
        let mut order = every.clone();
        prng.shuffle(&mut order);
        for first in (0..n).step_by(training.batch_size) {
            let batch = &order[first..(first + training.batch_size).min(n)];
            plane.mark_all(batch, "frontier");
            let (slope_w, slope_b) = gradient(xs, ys, batch, w, b);
            w -= step * slope_w;
            b -= step * slope_b;
            updates += 1;
            plane.path("minibatch fit", &line(plane, w, b), false, "tree");
            chart.add(
                "minibatch",
                epoch as f64 + (first + batch.len()) as f64 / n as f64,
                mean_squared_error(xs, ys, w, b),
            );
            plane.mark_all(batch, "idle");
        }
        t.set("minibatch updates", updates);

        // Full-batch descent takes one step per pass, on the exact slope.
        let (slope_w, slope_b) = gradient(xs, ys, &every, full_w, full_b);
        full_w -= step * slope_w;
        full_b -= step * slope_b;
        plane.path("full-batch fit", &line(plane, full_w, full_b), false, "active");
        chart.add("full batch", epoch + 1, mean_squared_error(xs, ys, full_w, full_b));
    }

    t.set("w", w);
    t.set("b", b);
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
    t.legend("frontier", "In this batch");
    t.legend("tree", "Minibatch fit");
    t.legend("active", "Full-batch fit");
    let chart = t.plot("error", &["minibatch", "full batch"], "epoch", "mean squared error");
    let mut prng = Prng::new(input["seed"].as_u64());
    let training = Training {
        rate: input["rate"].as_f64(),
        decay: input["decay"].as_f64(),
        batch_size: input["batch_size"].as_usize(),
        epochs: input["epochs"].as_i64(),
    };
    train(&plane, &chart, t, &xs, &ys, &training, &mut prng);
}
