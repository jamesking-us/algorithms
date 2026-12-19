//! Softmax regression: one linear score per class, turned into probabilities, trained by gradient descent on cross-entropy.

use algoviz::prelude::*;

// The colour of group k on the plane is the colour of state COLOURS[k], so a region can match its points.
const COLOURS: [&str; 4] = ["tree", "active", "done", "pivot"];

type Weights = Vec<[f64; 3]>; // w_x, w_y, b for each class
type Polygon = Vec<(f64, f64)>;

/// Each class's score w_x·x + w_y·y + b at a position.
fn scores(weights: &Weights, x: f64, y: f64) -> Vec<f64> {
    let mut z = Vec::new();
    for w in weights {
        z.push(w[0] * x + w[1] * y + w[2]);
    }
    z
}

/// The largest of the values.
fn largest(values: &[f64]) -> f64 {
    let mut top = values[0];
    for &value in &values[1..] {
        if value > top {
            top = value;
        }
    }
    top
}

/// The softmax of the scores, shifted by the largest score so that no exponential overflows.
fn probabilities(weights: &Weights, x: f64, y: f64) -> Vec<f64> {
    let z = scores(weights, x, y);
    let top = largest(&z);
    let mut p = Vec::new();
    for score in z {
        p.push(fmath::exp(score - top));
    }
    let mut total = 0.0;
    for value in &p {
        total += value;
    }
    for value in &mut p {
        *value /= total;
    }
    p
}

/// The average of -log(probability given to the right class).
fn cross_entropy(weights: &Weights, xs: &[f64], ys: &[f64], labels: &[usize]) -> f64 {
    let mut total = 0.0;
    for i in 0..xs.len() {
        let z = scores(weights, xs[i], ys[i]);
        let top = largest(&z);
        let mut spread = 0.0;
        for score in &z {
            spread += fmath::exp(score - top);
        }
        // -log softmax, written as log-sum-exp minus the right score, so that it never asks for log(0).
        total += top + fmath::log(spread) - z[labels[i]];
    }
    total / xs.len() as f64
}

/// The class with the highest score; the earliest of several equal.
fn predict(weights: &Weights, x: f64, y: f64) -> usize {
    let z = scores(weights, x, y);
    let mut best = 0;
    for k in 1..z.len() {
        if z[k] > z[best] {
            best = k;
        }
    }
    best
}

/// The part of a convex polygon where a·x + b·y + c >= 0 (one step of Sutherland-Hodgman).
fn clip(polygon: &Polygon, a: f64, b: f64, c: f64) -> Polygon {
    let mut kept = Polygon::new();
    for k in 0..polygon.len() {
        let (px, py) = polygon[k];
        let (qx, qy) = polygon[(k + 1) % polygon.len()];
        let p_side = a * px + b * py + c;
        let q_side = a * qx + b * qy + c;
        if p_side >= 0.0 {
            kept.push((px, py));
        }
        if (p_side >= 0.0) != (q_side >= 0.0) {
            let share = p_side / (p_side - q_side);
            kept.push((px + share * (qx - px), py + share * (qy - py)));
        }
    }
    kept
}

/// Where class k scores at least as high as every other class: the plane cut by one line per rival.
fn region(plane: &TracedPlane, weights: &Weights, k: usize) -> Polygon {
    let mut polygon = vec![
        (plane.x_min(), plane.y_min()),
        (plane.x_max(), plane.y_min()),
        (plane.x_max(), plane.y_max()),
        (plane.x_min(), plane.y_max()),
    ];
    for j in 0..weights.len() {
        if j != k && !polygon.is_empty() {
            polygon = clip(
                &polygon,
                weights[k][0] - weights[j][0],
                weights[k][1] - weights[j][1],
                weights[k][2] - weights[j][2],
            );
        }
    }
    if polygon.len() >= 3 { polygon } else { Polygon::new() }
}

/// Start with every score zero and take one step downhill per epoch. Return the weights, one row per class.
#[allow(clippy::too_many_arguments)]
fn softmax_regression(
    plane: &TracedPlane,
    table: &mut TracedGrid,
    chart: &TracedPlot,
    t: &Tracer,
    xs: &[f64],
    ys: &[f64],
    labels: &[usize],
    classes: usize,
    rate: f64,
    epochs: i64,
    every: i64,
) -> Weights {
    let n = xs.len() as f64;
    let mut weights: Weights = vec![[0.0, 0.0, 0.0]; classes];
    for epoch in 1..=epochs {
        chart.add("loss", epoch - 1, cross_entropy(&weights, xs, ys, labels));
        // The slope for class k: each point pulls by (probability of k) - (1 if k is its class else 0).
        let mut slopes: Weights = vec![[0.0, 0.0, 0.0]; classes];
        for i in 0..xs.len() {
            let p = probabilities(&weights, xs[i], ys[i]);
            for k in 0..classes {
                let error = p[k] - if labels[i] == k { 1.0 } else { 0.0 };
                slopes[k][0] += error * xs[i];
                slopes[k][1] += error * ys[i];
                slopes[k][2] += error;
            }
        }
        for k in 0..classes {
            for m in 0..3 {
                weights[k][m] -= rate * slopes[k][m] / n;
            }
        }

        if epoch % every == 0 || epoch == epochs {
            t.set("epoch", epoch);
            for k in 0..classes {
                for m in 0..3 {
                    table.set_real(k, m, weights[k][m]);
                }
                plane.path(&format!("class {}", k + 1), &region(plane, &weights, k), true, COLOURS[k]);
            }
            let mut wrong = 0;
            for i in 0..xs.len() {
                if predict(&weights, xs[i], ys[i]) != labels[i] {
                    wrong += 1;
                }
            }
            t.set("mistakes", wrong);
        }
    }
    chart.add("loss", epochs, cross_entropy(&weights, xs, ys, labels));
    weights
}

pub fn run(input: &Json, t: &Tracer) {
    let mut classes = 0;
    for item in input["points"].as_array() {
        let needed = item[2].as_usize() + 1;
        if needed > classes {
            classes = needed;
        }
    }
    for k in 0..classes {
        t.legend(COLOURS[k], &format!("Class {}", k + 1));
    }
    let mut plane = t.plane("data", &input["plane"]);
    let mut xs = Vec::new();
    let mut ys = Vec::new();
    let mut labels = Vec::new();
    for item in input["points"].as_array() {
        let label = item[2].as_usize();
        let point = plane.add(item[0].as_f64(), item[1].as_f64());
        plane.group(point, label);
        xs.push(item[0].as_f64());
        ys.push(item[1].as_f64());
        labels.push(label);
    }
    let names: Vec<String> = (0..classes).map(|k| format!("class {}", k + 1)).collect();
    let mut table = t.table("weights", &names, &["w_x", "w_y", "b"]);
    let chart = t.plot("loss", &["loss"], "epoch", "cross-entropy");
    softmax_regression(
        &plane,
        &mut table,
        &chart,
        t,
        &xs,
        &ys,
        &labels,
        classes,
        input["learning_rate"].as_f64(),
        input["epochs"].as_i64(),
        input["every"].as_i64(),
    );
}
