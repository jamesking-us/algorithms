//! Newton's method: find where a curve crosses zero by following its tangent line, again and again.

use algoviz::prelude::*;

/// The polynomial at x, by Horner's rule. coefficients[k] multiplies x to the power k.
fn value(coefficients: &[f64], x: f64) -> f64 {
    let mut total = 0.0;
    for k in (0..coefficients.len()).rev() {
        total = total * x + coefficients[k];
    }
    total
}

/// The derivative of the polynomial at x: the slope of its tangent line there.
fn slope(coefficients: &[f64], x: f64) -> f64 {
    let mut total = 0.0;
    for k in (1..coefficients.len()).rev() {
        total = total * x + k as f64 * coefficients[k];
    }
    total
}

/// Return an x where the polynomial is within tolerance of zero, or nothing if the method does not get there.
fn newton(
    coefficients: &[f64],
    mut x: f64,
    tolerance: f64,
    max_steps: i64,
    plane: &mut TracedPlane,
    chart: &TracedPlot,
    t: &Tracer,
) -> Option<f64> {
    for step in 0..=max_steps {
        let y = value(coefficients, x);
        let point = plane.add_with(x, y, format!("x{step}").as_str(), "dot");
        chart.add("estimate", step, x);
        t.set("x", x);
        t.set("f(x)", y);
        if y.abs() <= tolerance {
            plane.mark(point, "path");
            return Some(x);
        }
        if step == max_steps {
            break;
        }
        let m = slope(coefficients, x);
        if m == 0.0 {
            t.note("The tangent here is flat. It never meets the axis, so there is no next estimate.");
            plane.mark(point, "rejected");
            return None;
        }
        let next_x = x - y / m; // where the tangent line at (x, y) crosses the axis
        plane.path("tangent", &[(x, y), (next_x, 0.0)], false, "active");
        x = next_x;
    }
    t.note(format!("Still not at a root after {max_steps} steps: give up"));
    None
}

pub fn run(input: &Json, t: &Tracer) {
    let coefficients = input["coefficients"].as_f64_vec();
    let mut plane = t.plane("curve", &input["plane"]);
    let samples = 48;
    let mut curve = Vec::new();
    for k in 0..=samples {
        let x = plane.x_min() + (plane.x_max() - plane.x_min()) * k as f64 / samples as f64;
        curve.push((x, value(&coefficients, x)));
    }
    plane.path("curve", &curve, false, None);
    plane.path("axis", &[(plane.x_min(), 0.0), (plane.x_max(), 0.0)], false, None);
    let chart = t.plot("estimates", &["estimate"], "step", "x");
    newton(
        &coefficients,
        input["start"].as_f64(),
        input["tolerance"].as_f64(),
        input["max_steps"].as_i64(),
        &mut plane,
        &chart,
        t,
    );
}
