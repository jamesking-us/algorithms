//! Secant method: find a root by following the line through the last two estimates to where it crosses zero.

use algoviz::prelude::*;

/// The polynomial at x, by Horner's rule. coefficients[k] multiplies x to the power k.
fn value(coefficients: &[f64], x: f64) -> f64 {
    let mut total = 0.0;
    for k in (0..coefficients.len()).rev() {
        total = total * x + coefficients[k];
    }
    total
}

/// log10 |y|, the size of f(x) as a power of ten: -6 means f(x) is about 0.000001. Zero counts as 1e-16.
fn digits(y: f64) -> f64 {
    fmath::log(y.abs().max(1e-16)) / fmath::log(10.0)
}

/// Return an x where the polynomial is within tolerance of zero, or nothing if the method does not get there.
#[allow(clippy::too_many_arguments)]
fn secant(
    coefficients: &[f64],
    mut x0: f64,
    mut x1: f64,
    tolerance: f64,
    max_steps: i64,
    plane: &mut TracedPlane,
    chart: &TracedPlot,
    t: &Tracer,
) -> Option<f64> {
    let mut f0 = value(coefficients, x0);
    let mut f1 = value(coefficients, x1);
    let mut older = plane.add_with(x0, f0, "x0", "dot");
    let mut newer = plane.add_with(x1, f1, "x1", "dot");
    chart.add("secant", 1, digits(f0));
    chart.add("secant", 2, digits(f1));
    for step in 2..max_steps + 2 {
        if f1.abs() <= tolerance {
            plane.mark(newer, "path");
            return Some(x1);
        }
        if f1 == f0 {
            t.note("The last two points are level: the line through them never meets the axis");
            plane.mark_all(&[older, newer], "rejected");
            return None;
        }
        let x2 = x1 - f1 * (x1 - x0) / (f1 - f0); // where the line through (x0, f0) and (x1, f1) crosses the axis
        if x2.abs() > 1e6 {
            t.note(
                "The line through the last two points is nearly level and sends the next estimate far away: give up",
            );
            return None;
        }
        plane.path("secant", &[(x0, f0), (x1, f1), (x2, 0.0)], false, "active");
        let f2 = value(coefficients, x2);
        plane.mark(older, "visited");
        older = newer;
        newer = plane.add_with(x2, f2, format!("x{step}").as_str(), "dot");
        chart.add("secant", step + 1, digits(f2));
        t.set("x", x2);
        t.set("f(x)", f2);
        x0 = x1;
        f0 = f1;
        x1 = x2;
        f1 = f2;
    }
    if f1.abs() <= tolerance {
        plane.mark(newer, "path");
        return Some(x1);
    }
    t.note(format!("Still not at a root after {max_steps} steps: give up"));
    None
}

/// Bisection on the same function, for comparison: only how close each midpoint is to a root is drawn.
fn bisection(
    coefficients: &[f64],
    mut a: f64,
    mut b: f64,
    tolerance: f64,
    max_steps: i64,
    chart: &TracedPlot,
) -> Option<f64> {
    let mut fa = value(coefficients, a);
    let fb = value(coefficients, b);
    chart.add("bisection", 1, digits(fa));
    chart.add("bisection", 2, digits(fb));
    for step in 1..=max_steps {
        let m = a + (b - a) / 2.0;
        let fm = value(coefficients, m);
        chart.add("bisection", step + 2, digits(fm));
        if fm.abs() <= tolerance {
            return Some(m);
        }
        if (fa < 0.0) == (fm < 0.0) {
            a = m;
            fa = fm;
        } else {
            b = m;
        }
    }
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
    let chart = t.plot("accuracy", &["secant", "bisection"], "evaluations of f", "log10 |f(x)|");
    let x0 = input["x0"].as_f64();
    let x1 = input["x1"].as_f64();
    let tolerance = input["tolerance"].as_f64();
    secant(&coefficients, x0, x1, tolerance, input["max_steps"].as_i64(), &mut plane, &chart, t);
    let f0 = value(&coefficients, x0);
    let f1 = value(&coefficients, x1);
    if f0 != 0.0 && f1 != 0.0 && (f0 < 0.0) != (f1 < 0.0) {
        t.note("For comparison, bisection on the same function, starting from the same two points");
        bisection(&coefficients, x0, x1, tolerance, input["bisection_steps"].as_i64(), &chart);
    } else {
        t.note("f has the same sign at both starting points, so bisection could not even start from them");
    }
}
