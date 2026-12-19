//! Lagrange interpolation: the one polynomial of lowest degree through a set of points, built as a sum of basis polynomials.
//!
//! The basis polynomial L_i is 1 at the i-th point's x and 0 at every other point's x. Scaled by y_i, it
//! passes through point i and vanishes at the others, so adding the scaled basis polynomials of all the
//! points gives a curve through every one of them.

use algoviz::prelude::*;

type Line = Vec<(f64, f64)>;

/// L_i(x): the product over every other node j of (x − x_j) / (x_i − x_j).
fn basis(xs: &[f64], i: usize, x: f64) -> f64 {
    let mut product = 1.0;
    for j in 0..xs.len() {
        if j != i {
            product *= (x - xs[j]) / (xs[i] - xs[j]);
        }
    }
    product
}

/// Return the interpolating polynomial at each sample x, drawing it as the terms y_i · L_i are added.
fn interpolate(xs: &[f64], ys: &[f64], samples: &[f64], plane: &TracedPlane, nodes: &[usize]) -> Vec<f64> {
    let mut total = vec![0.0; samples.len()];
    for i in 0..xs.len() {
        plane.mark(nodes[i], "active");
        let mut term = Line::new();
        for k in 0..samples.len() {
            let height = ys[i] * basis(xs, i, samples[k]);
            term.push((samples[k], height));
            total[k] += height;
        }
        plane.path("newest term", &term, false, "frontier");
        let mut sum = Line::new();
        for k in 0..samples.len() {
            sum.push((samples[k], total[k]));
        }
        plane.path("interpolant", &sum, false, "path");
        plane.mark(nodes[i], "done");
    }
    plane.path("newest term", &[], false, None);
    total
}

/// Runge's function 1 / (1 + 25x²): smooth, yet hard to interpolate at equally spaced points.
fn runge(x: f64) -> f64 {
    1.0 / (1.0 + 25.0 * x * x)
}

pub fn run(input: &Json, t: &Tracer) {
    t.legend("frontier", "The newest term");
    t.legend("path", "Interpolant");
    let mut plane = t.plane("plane", &input["plane"]);
    let mut xs = Vec::new();
    let mut ys = Vec::new();
    let given = input.contains("points");
    if given {
        for point in input["points"].as_array() {
            xs.push(point[0].as_f64());
            ys.push(point[1].as_f64());
        }
    } else {
        // Samples of Runge's function at n nodes on [-1, 1], equally spaced or at Chebyshev points.
        let n = input["nodes"].as_i64();
        for k in 0..n {
            let x = if input["spacing"].as_str() == "chebyshev" {
                -fmath::cos((2 * k + 1) as f64 * fmath::PI / (2 * n) as f64) // crowded towards the ends
            } else {
                -1.0 + 2.0 * k as f64 / (n - 1) as f64
            };
            xs.push(x);
            ys.push(runge(x));
        }
    }
    let count = 80;
    let mut samples = Vec::new();
    for k in 0..=count {
        samples.push(plane.x_min() + (plane.x_max() - plane.x_min()) * k as f64 / count as f64);
    }
    if !given {
        let mut function = Line::new();
        for &x in &samples {
            function.push((x, runge(x)));
        }
        plane.path("Runge's function", &function, false, None);
    }
    let mut nodes = Vec::new();
    for i in 0..xs.len() {
        nodes.push(plane.add_with(xs[i], ys[i], format!("P{i}").as_str(), "dot"));
    }
    let curve = interpolate(&xs, &ys, &samples, &plane, &nodes);
    t.set("degree", xs.len() as i64 - 1);
    if !given {
        let mut worst: f64 = 0.0; // how far the interpolant strays from the function between -1 and 1
        for k in 0..samples.len() {
            if -1.0 <= samples[k] && samples[k] <= 1.0 {
                worst = worst.max((curve[k] - runge(samples[k])).abs());
            }
        }
        t.set("largest error", worst);
    }
}
