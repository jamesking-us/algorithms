//! The Lotka-Volterra equations: prey that breed and predators that eat them, integrated with RK4.
//!
//! With x prey and y predators, x' = alpha * x - beta * x * y (prey breed and are eaten) and
//! y' = delta * x * y - gamma * y (predators grow by eating and die off). Neither population settles: plenty of prey
//! feeds the predators, the predators eat the prey down, then starve, and the prey recover. In the phase plane of
//! (x, y) every solution is a closed orbit round the equilibrium (gamma / delta, alpha / beta), because the quantity
//! V = delta * x - gamma * ln x + beta * y - alpha * ln y never changes. Each step of the classical fourth-order
//! Runge-Kutta method (RK4) samples the slope four times; Euler's method, shown for comparison, samples it once and
//! spirals outwards.

use algoviz::prelude::*;

/// The four rates of the Lotka-Volterra equations.
struct Model {
    alpha: f64,
    beta: f64,
    gamma: f64,
    delta: f64,
}

impl Model {
    /// (x', y'): how fast prey and predators change.
    fn slope(&self, x: f64, y: f64) -> (f64, f64) {
        (self.alpha * x - self.beta * x * y, self.delta * x * y - self.gamma * y)
    }

    /// V = delta * x - gamma * ln x + beta * y - alpha * ln y, the same all along an exact orbit.
    fn conserved(&self, x: f64, y: f64) -> f64 {
        self.delta * x - self.gamma * fmath::log(x) + self.beta * y - self.alpha * fmath::log(y)
    }
}

/// One step along a weighted average of the slopes at the start, twice at the middle and at the end.
fn rk4_step(f: &Model, x: f64, y: f64, h: f64) -> (f64, f64) {
    let (kx1, ky1) = f.slope(x, y);
    let (kx2, ky2) = f.slope(x + h / 2.0 * kx1, y + h / 2.0 * ky1);
    let (kx3, ky3) = f.slope(x + h / 2.0 * kx2, y + h / 2.0 * ky2);
    let (kx4, ky4) = f.slope(x + h * kx3, y + h * ky3);
    (x + h / 6.0 * (kx1 + 2.0 * kx2 + 2.0 * kx3 + kx4), y + h / 6.0 * (ky1 + 2.0 * ky2 + 2.0 * ky3 + ky4))
}

/// Show V, which is only defined while both populations are positive.
fn show_conserved(t: &Tracer, name: &str, f: &Model, x: f64, y: f64) {
    if x > 0.0 && y > 0.0 {
        t.set(name, f.conserved(x, y));
    }
}

/// One step along the slope at the start.
fn euler_step(f: &Model, x: f64, y: f64, h: f64) -> (f64, f64) {
    let (kx, ky) = f.slope(x, y);
    (x + h * kx, y + h * ky)
}

/// Take `steps` steps of size h from (x, y), drawing the populations over time and the orbit in the phase plane.
/// With `euler`, also follow Euler's method from the same start. Returns where RK4 ends.
#[allow(clippy::too_many_arguments)]
fn simulate(
    f: &Model,
    mut x: f64,
    mut y: f64,
    h: f64,
    steps: i64,
    euler: bool,
    plane: &mut TracedPlane,
    chart: &TracedPlot,
    t: &Tracer,
) -> (f64, f64) {
    let now = plane.add_with(x, y, "now", "dot");
    plane.path("RK4 orbit", &[(x, y)], false, "path");
    chart.add("prey", 0, x);
    chart.add("predators", 0, y);
    show_conserved(t, "V (RK4)", f, x, y);
    let mut ex = x;
    let mut ey = y;
    if euler {
        plane.path("Euler orbit", &[(ex, ey)], false, "pivot");
    }
    for step in 1..=steps {
        (x, y) = rk4_step(f, x, y, h);
        plane.extend("RK4 orbit", x, y);
        plane.move_to(now, x, y);
        chart.add("prey", step as f64 * h, x);
        chart.add("predators", step as f64 * h, y);
        show_conserved(t, "V (RK4)", f, x, y);
        if euler {
            (ex, ey) = euler_step(f, ex, ey, h);
            plane.extend("Euler orbit", ex, ey);
            show_conserved(t, "V (Euler)", f, ex, ey);
        }
    }
    (x, y)
}

pub fn run(input: &Json, t: &Tracer) {
    t.legend("path", "RK4 orbit");
    t.legend("pivot", "Euler orbit");
    let f = Model {
        alpha: input["alpha"].as_f64(),
        beta: input["beta"].as_f64(),
        gamma: input["gamma"].as_f64(),
        delta: input["delta"].as_f64(),
    };
    let mut plane = t.plane("phase plane", &input["plane"]);
    plane.add_with(f.gamma / f.delta, f.alpha / f.beta, "equilibrium", "diamond");
    let chart = t.plot("populations", &["prey", "predators"], "time", "population");
    let h = input["step"].as_f64();
    t.set("h", h);
    simulate(
        &f,
        input["prey"].as_f64(),
        input["predators"].as_f64(),
        h,
        input["steps"].as_i64(),
        input["euler"].as_bool(),
        &mut plane,
        &chart,
        t,
    );
}
