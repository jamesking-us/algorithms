//! Trapezoid and Simpson's rules: estimate the area under a curve from its values at equally spaced points.
//!
//! The trapezoid rule joins neighbouring points with straight lines. Simpson's rule puts a parabola through
//! each pair of panels. Halving the panels keeps every point already used, so only the new midpoints cost
//! an evaluation.

use algoviz::prelude::*;

type Line = Vec<(f64, f64)>;

/// sin x, or a polynomial whose coefficients[k] multiplies x to the power k.
struct Function {
    kind: String,
    coefficients: Vec<f64>,
}

impl Function {
    fn at(&self, x: f64) -> f64 {
        if self.kind == "sine" {
            return fmath::sin(x);
        }
        let mut total = 0.0;
        for k in (0..self.coefficients.len()).rev() {
            total = total * x + self.coefficients[k];
        }
        total
    }

    /// The area from a to b worked out on paper: from the antiderivative, -cos x or the polynomial's.
    fn exact_integral(&self, a: f64, b: f64) -> f64 {
        if self.kind == "sine" {
            return fmath::cos(a) - fmath::cos(b);
        }
        self.antiderivative(b) - self.antiderivative(a)
    }

    fn antiderivative(&self, x: f64) -> f64 {
        let mut total = 0.0;
        for k in (0..self.coefficients.len()).rev() {
            total = total * x + self.coefficients[k] / (k + 1) as f64;
        }
        total * x
    }
}

/// h times (half the first value, every value in between, half the last).
fn trapezoid(ys: &[f64], h: f64) -> f64 {
    let mut total = (ys[0] + ys[ys.len() - 1]) / 2.0;
    for &y in &ys[1..ys.len() - 1] {
        total += y;
    }
    total * h
}

/// h/3 times the values weighted 1, 4, 2, 4, ..., 2, 4, 1. Needs an even number of panels.
fn simpson(ys: &[f64], h: f64) -> f64 {
    let mut total = ys[0] + ys[ys.len() - 1];
    for i in 1..ys.len() - 1 {
        total += (if i % 2 == 1 { 4.0 } else { 2.0 }) * ys[i];
    }
    total * h / 3.0
}

/// log10 of the error, so that each step down the chart is one more correct digit. Zero counts as 1e-16.
fn log_error(estimate: f64, exact: f64) -> f64 {
    fmath::log((estimate - exact).abs().max(1e-16)) / fmath::log(10.0)
}

/// The panels as one closed line: up each side, along each straight top, and back along the axis.
fn trapezoid_outline(xs: &[f64], ys: &[f64]) -> Line {
    let mut outline = vec![(xs[0], 0.0), (xs[0], ys[0])];
    for i in 1..xs.len() {
        outline.push((xs[i], ys[i]));
        outline.push((xs[i], 0.0));
        if i < xs.len() - 1 {
            outline.push((xs[i], ys[i]));
        }
    }
    outline
}

/// Each pair of panels topped by the parabola through its three points, drawn as eight short pieces.
fn simpson_outline(xs: &[f64], ys: &[f64], h: f64) -> Line {
    let mut outline = vec![(xs[0], 0.0), (xs[0], ys[0])];
    let mut i = 0;
    while i + 2 < xs.len() {
        let y0 = ys[i];
        let y1 = ys[i + 1];
        let y2 = ys[i + 2];
        for k in 1..=8 {
            let s = k as f64 / 4.0; // how far along the pair, in panels: 0 at its left end, 2 at its right
            let y = y0 * (s - 1.0) * (s - 2.0) / 2.0 - y1 * s * (s - 2.0) + y2 * s * (s - 1.0) / 2.0;
            outline.push((xs[i] + s * h, y));
        }
        outline.push((xs[i + 2], 0.0));
        if i + 2 < xs.len() - 1 {
            outline.push((xs[i + 2], ys[i + 2]));
        }
        i += 2;
    }
    outline
}

/// What the estimates are drawn on.
struct Views<'a> {
    plane: &'a mut TracedPlane,
    table: &'a mut TracedGrid,
    chart: &'a TracedPlot,
}

/// Return the trapezoid and Simpson estimates with max_panels panels, after showing every halving on the way.
fn integrate(f: &Function, a: f64, b: f64, max_panels: i64, views: Views, t: &Tracer) -> (f64, f64) {
    let Views { plane, table, chart } = views;
    let exact = f.exact_integral(a, b);
    t.set("exact area", exact);
    let mut xs = vec![a, b];
    let mut ys = vec![f.at(a), f.at(b)];
    plane.add(a, ys[0]);
    plane.add(b, ys[1]);
    let mut panels: i64 = 1;
    let mut column = 0;
    let mut estimates = (0.0, 0.0);
    while panels < max_panels {
        panels *= 2;
        let h = (b - a) / panels as f64;
        // Keep the old points and evaluate f only at the midpoints between them.
        let mut new_xs = vec![a];
        let mut new_ys = vec![ys[0]];
        for i in 1..=panels {
            if i % 2 == 0 {
                new_xs.push(xs[(i / 2) as usize]);
                new_ys.push(ys[(i / 2) as usize]);
            } else {
                let x = a + i as f64 * h;
                let y = f.at(x);
                let point = plane.add(x, y);
                plane.probe(point);
                new_xs.push(x);
                new_ys.push(y);
            }
        }
        xs = new_xs;
        ys = new_ys;
        t.set("panels", panels);
        t.set("evaluations of f", panels + 1);
        let by_trapezoid = trapezoid(&ys, h);
        plane.path("parabolas", &[], false, None);
        plane.path("trapezoids", &trapezoid_outline(&xs, &ys), true, "frontier");
        table.set_real(0, column, by_trapezoid);
        table.set_real(1, column, (by_trapezoid - exact).abs());
        chart.add("trapezoid", panels, log_error(by_trapezoid, exact));
        let by_simpson = simpson(&ys, h);
        plane.path("parabolas", &simpson_outline(&xs, &ys, h), true, "path");
        table.set_real(2, column, by_simpson);
        table.set_real(3, column, (by_simpson - exact).abs());
        chart.add("Simpson", panels, log_error(by_simpson, exact));
        estimates = (by_trapezoid, by_simpson);
        column += 1;
    }
    estimates
}

pub fn run(input: &Json, t: &Tracer) {
    t.legend("frontier", "Trapezoids");
    t.legend("path", "Simpson's parabolas");
    let mut f = Function { kind: input["function"].as_str().to_string(), coefficients: Vec::new() };
    if input.contains("coefficients") {
        f.coefficients = input["coefficients"].as_f64_vec();
    }
    let a = input["a"].as_f64();
    let b = input["b"].as_f64();
    let max_panels = input["max_panels"].as_i64();
    let mut plane = t.plane("curve", &input["plane"]);
    let samples = 64;
    let mut curve = Line::new();
    for k in 0..=samples {
        let x = plane.x_min() + (plane.x_max() - plane.x_min()) * k as f64 / samples as f64;
        curve.push((x, f.at(x)));
    }
    plane.path("curve", &curve, false, None);
    plane.path("axis", &[(plane.x_min(), 0.0), (plane.x_max(), 0.0)], false, None);
    let mut columns = Vec::new();
    let mut panels = 2;
    while panels <= max_panels {
        columns.push(panels.to_string());
        panels *= 2;
    }
    let mut table = t.table("estimates", &["trapezoid", "trapezoid error", "Simpson", "Simpson error"], &columns);
    let chart = t.plot("errors", &["trapezoid", "Simpson"], "panels", "log10 error");
    integrate(&f, a, b, max_panels, Views { plane: &mut plane, table: &mut table, chart: &chart }, t);
}
