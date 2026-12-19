//! Perceptron: learn a straight line that separates two classes by correcting one mistake at a time.

use algoviz::prelude::*;

#[allow(dead_code)] // what a caller would use; the trace has shown it already
struct Weights {
    w1: f64,
    w2: f64,
    b: f64,
    converged: bool,
}

/// Class 1 on the positive side of the line w1·x + w2·y + b = 0, class 0 otherwise.
fn predict(w1: f64, w2: f64, b: f64, x: f64, y: f64) -> i64 {
    if w1 * x + w2 * y + b > 0.0 { 1 } else { 0 }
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

/// Return the weights w1, w2, b and whether an epoch passed without a mistake.
fn perceptron(
    plane: &mut TracedPlane,
    chart: &TracedPlot,
    t: &Tracer,
    points: &[usize],
    labels: &[i64],
    max_epochs: i64,
) -> Weights {
    let mut w1 = 0.0;
    let mut w2 = 0.0;
    let mut b = 0.0;
    for epoch in 1..=max_epochs {
        t.set("epoch", epoch);
        let mut mistakes = 0;
        for (i, &point) in points.iter().enumerate() {
            plane.probe(point);
            let x = plane.x(point);
            let y = plane.y(point);
            let error = labels[i] - predict(w1, w2, b, x, y);
            if error != 0 {
                // The update rule: add the point to the weights if it should be on the
                // positive side, subtract it if it should be on the other.
                mistakes += 1;
                plane.mark(point, "active");
                w1 += error as f64 * x;
                w2 += error as f64 * y;
                b += error as f64;
                plane.path("boundary", &boundary(plane, w1, w2, b), false, None);
                plane.mark(point, "idle");
            }
        }
        chart.add("mistakes", epoch, mistakes);
        if mistakes == 0 {
            plane.path("boundary", &boundary(plane, w1, w2, b), false, "path");
            return Weights { w1, w2, b, converged: true };
        }
    }
    t.note(format!("Stopped at the limit of {max_epochs} epochs: the last one still made mistakes"));
    Weights { w1, w2, b, converged: false }
}

pub fn run(input: &Json, t: &Tracer) {
    let mut plane = t.plane("data", &input["plane"]);
    let mut points = Vec::new();
    let mut labels = Vec::new();
    for item in input["points"].as_array() {
        let label = item[2].as_i64();
        let point = plane.add(item[0].as_f64(), item[1].as_f64());
        plane.group(point, label);
        points.push(point);
        labels.push(label);
    }
    let chart = t.plot("mistakes", &["mistakes"], "epoch", "mistakes");
    perceptron(&mut plane, &chart, t, &points, &labels, input["max_epochs"].as_i64());
}
