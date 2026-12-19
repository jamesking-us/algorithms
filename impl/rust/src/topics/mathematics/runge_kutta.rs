//! Runge-Kutta methods: follow the solution of y′ = f(t, y) in steps of size h, comparing Euler's method with RK4.
//!
//! Euler's method moves along the slope at the start of each step. The classical fourth-order Runge-Kutta
//! method (RK4) measures the slope four times, at the start, twice at the middle and at the end, and moves
//! along a weighted average of them. Halving h divides Euler's error by about 2 and RK4's by about 16.

use algoviz::prelude::*;

type Line = Vec<(f64, f64)>;

/// y′ = r·y (exponential growth or decay), or y′ = r·y·(1 − y) (logistic growth).
struct Equation {
    kind: String,
    rate: f64,
    t0: f64,
    y0: f64,
}

impl Equation {
    fn slope(&self, _t: f64, y: f64) -> f64 {
        // neither equation depends on t directly
        if self.kind == "logistic" {
            return self.rate * y * (1.0 - y);
        }
        self.rate * y
    }

    /// The true solution through (t0, y0), worked out on paper, for measuring the error.
    fn exact(&self, t: f64) -> f64 {
        let growth = fmath::exp(self.rate * (t - self.t0));
        if self.kind == "logistic" {
            return self.y0 * growth / (1.0 - self.y0 + self.y0 * growth);
        }
        self.y0 * growth
    }
}

/// One step along the slope at the start.
fn euler_step(f: &Equation, t: f64, y: f64, h: f64) -> f64 {
    y + h * f.slope(t, y)
}

/// A short line through (t, y) with the given slope, a quarter of a step to either side.
fn slope_mark(t: f64, y: f64, slope: f64, h: f64) -> Line {
    let reach = h / 4.0;
    vec![(t - reach, y - reach * slope), (t + reach, y + reach * slope)]
}

/// One step along a weighted average of four slopes, each drawn as a short line where it was measured.
fn rk4_step(f: &Equation, t: f64, y: f64, h: f64, plane: &TracedPlane) -> f64 {
    let half = h / 2.0;
    let k1 = f.slope(t, y);
    plane.path("slope k1", &slope_mark(t, y, k1, h), false, "active");
    let k2 = f.slope(t + half, y + half * k1);
    plane.path("slope k2", &slope_mark(t + half, y + half * k1, k2, h), false, "active");
    let k3 = f.slope(t + half, y + half * k2);
    plane.path("slope k3", &slope_mark(t + half, y + half * k2, k3, h), false, "active");
    let k4 = f.slope(t + h, y + h * k3);
    plane.path("slope k4", &slope_mark(t + h, y + h * k3, k4, h), false, "active");
    y + h * (k1 + 2.0 * k2 + 2.0 * k3 + k4) / 6.0
}

/// log10 of the error, so that each step down the chart is one more correct digit. Zero counts as 1e-16.
fn log_error(estimate: f64, exact: f64) -> f64 {
    fmath::log((estimate - exact).abs().max(1e-16)) / fmath::log(10.0)
}

/// Take `steps` steps of size h with both methods side by side. Return where each ends.
fn solve(f: &Equation, h: f64, steps: i64, plane: &TracedPlane, chart: &TracedPlot, t: &Tracer) -> (f64, f64) {
    let mut by_euler = f.y0;
    let mut by_rk4 = f.y0;
    plane.path("Euler path", &[(f.t0, by_euler)], false, "rejected");
    plane.path("RK4 path", &[(f.t0, by_rk4)], false, "path");
    for step in 1..=steps {
        let start = f.t0 + (step - 1) as f64 * h; // from t0 each time, so that rounding does not pile up
        by_euler = euler_step(f, start, by_euler, h);
        plane.extend("Euler path", start + h, by_euler);
        by_rk4 = rk4_step(f, start, by_rk4, h, plane);
        plane.extend("RK4 path", start + h, by_rk4);
        let exact = f.exact(f.t0 + step as f64 * h);
        t.set("t", f.t0 + step as f64 * h);
        t.set("Euler", by_euler);
        t.set("RK4", by_rk4);
        t.set("exact", exact);
        chart.add("Euler", f.t0 + step as f64 * h, log_error(by_euler, exact));
        chart.add("RK4", f.t0 + step as f64 * h, log_error(by_rk4, exact));
    }
    for name in ["slope k1", "slope k2", "slope k3", "slope k4"] {
        plane.path(name, &[], false, None);
    }
    (by_euler, by_rk4)
}

pub fn run(input: &Json, t: &Tracer) {
    t.legend("rejected", "Euler");
    t.legend("path", "RK4");
    t.legend("active", "RK4's four slopes");
    let f = Equation {
        kind: input["equation"].as_str().to_string(),
        rate: input["rate"].as_f64(),
        t0: input["t0"].as_f64(),
        y0: input["y0"].as_f64(),
    };
    let h = input["step"].as_f64();
    let steps = input["steps"].as_i64();
    let plane = t.plane("solution", &input["plane"]);
    let samples = 64;
    let mut curve = Line::new();
    for k in 0..=samples {
        let time = f.t0 + steps as f64 * h * k as f64 / samples as f64;
        curve.push((time, f.exact(time)));
    }
    plane.path("exact solution", &curve, false, None);
    let chart = t.plot("errors", &["Euler", "RK4"], "t", "log10 error");
    solve(&f, h, steps, &plane, &chart, t);
}
