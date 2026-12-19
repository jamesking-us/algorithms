//! BFGS: a quasi-Newton method that learns the curvature of the function from its own steps.
//!
//! Keep a matrix H that stands in for the inverse of the Hessian, starting from the identity.
//! Each iteration steps along p = −H·g with a backtracking line search, and then corrects H so
//! that it maps the change in gradient y back to the step s just taken (H·y = s). No second
//! derivative is ever computed, yet near the minimum the steps become Newton steps.

use algoviz::prelude::*;

const LN10: f64 = std::f64::consts::LN_10;
const ARMIJO: f64 = 1e-4; // the share of the predicted drop a step must achieve
const MAX_HALVINGS: i64 = 40;

type Vec2 = [f64; 2];
type Mat = [Vec2; 2];

/// A surface is [valley, bend]: f = (x − 1)² + valley·(y − bend·x²)².
/// With bend 1 and valley 100 it is Rosenbrock's banana; with bend 0 a stretched bowl.
struct Surface {
    valley: f64,
    bend: f64,
}

/// The function to minimise. Its minimum is 0, at (1, bend).
fn value(s: &Surface, x: f64, y: f64) -> f64 {
    let r = y - s.bend * x * x;
    (x - 1.0) * (x - 1.0) + s.valley * r * r
}

fn gradient(s: &Surface, x: f64, y: f64) -> Vec2 {
    let r = y - s.bend * x * x;
    [2.0 * (x - 1.0) - 4.0 * s.valley * s.bend * x * r, 2.0 * s.valley * r]
}

/// Halve the step length from 1 until f drops by at least a small share of what the slope promises.
fn line_search(s: &Surface, x: &Vec2, g: &Vec2, p: &Vec2) -> f64 {
    let here = value(s, x[0], x[1]);
    let slope = g[0] * p[0] + g[1] * p[1]; // negative along a downhill direction
    let mut alpha = 1.0;
    for _ in 0..MAX_HALVINGS {
        if value(s, x[0] + alpha * p[0], x[1] + alpha * p[1]) <= here + ARMIJO * alpha * slope {
            break;
        }
        alpha /= 2.0;
    }
    alpha
}

/// log₁₀ of the length of the gradient, from its square.
fn slope_digits(g: &Vec2) -> f64 {
    let gg = (g[0] * g[0] + g[1] * g[1]).max(1e-32);
    fmath::log(gg) / (2.0 * LN10)
}

/// The BFGS update of the inverse Hessian, in place: H ← (I − ρ·s·yᵀ)·H·(I − ρ·y·sᵀ) + ρ·s·sᵀ, ρ = 1 / (yᵀs).
///
/// Written out for a symmetric H with v = H·y, this is
/// H ← H + (yᵀs + yᵀv)·s·sᵀ / (yᵀs)² − (v·sᵀ + s·vᵀ) / (yᵀs).
/// It is skipped, returning false, when yᵀs is not positive: the update would spoil H.
fn update(h: &mut Mat, s: &Vec2, y: &Vec2) -> bool {
    let sy = s[0] * y[0] + s[1] * y[1];
    if sy <= 0.0 {
        return false;
    }
    let v = [h[0][0] * y[0] + h[0][1] * y[1], h[1][0] * y[0] + h[1][1] * y[1]];
    let yv = y[0] * v[0] + y[1] * v[1];
    let grow = (sy + yv) / (sy * sy);
    for i in 0..2 {
        for j in 0..2 {
            h[i][j] = h[i][j] + grow * s[i] * s[j] - (v[i] * s[j] + s[i] * v[j]) / sy;
        }
    }
    true
}

fn show_h(table: &mut TracedGrid, h: &Mat) {
    for (i, row) in h.iter().enumerate() {
        for (j, &value) in row.iter().enumerate() {
            table.set_real(i, j, value);
        }
    }
}

/// BFGS and steepest descent (with the same line search) from one start, a step each in turn.
fn race(
    plane: &mut TracedPlane,
    table: &mut TracedGrid,
    chart: &TracedPlot,
    t: &Tracer,
    s: &Surface,
    (start, tolerance, max_steps): (&Vec2, f64, i64),
) -> Vec2 {
    let limit = tolerance * tolerance;
    let mut x = *start;
    let mut g = gradient(s, x[0], x[1]);
    let mut h: Mat = [[1.0, 0.0], [0.0, 1.0]];
    let bfgs = plane.add_with(x[0], x[1], "BFGS", "dot");
    plane.path("BFGS trail", &[(x[0], x[1])], false, "path");
    chart.add("BFGS", 0, slope_digits(&g));
    show_h(table, &h);

    let mut sd = *start;
    let mut sd_g = g;
    let descent = plane.add_with(sd[0], sd[1], "steepest descent", "dot");
    plane.path("descent trail", &[(sd[0], sd[1])], false, "visited");
    chart.add("steepest descent", 0, slope_digits(&sd_g));

    let mut bfgs_running = g[0] * g[0] + g[1] * g[1] >= limit;
    let mut descent_running = bfgs_running;
    for step in 1..=max_steps {
        if !bfgs_running && !descent_running {
            break;
        }
        if bfgs_running {
            let p = [-(h[0][0] * g[0] + h[0][1] * g[1]), -(h[1][0] * g[0] + h[1][1] * g[1])];
            let alpha = line_search(s, &x, &g, &p);
            let step_s = [alpha * p[0], alpha * p[1]];
            x = [x[0] + step_s[0], x[1] + step_s[1]];
            let new_g = gradient(s, x[0], x[1]);
            let change_y = [new_g[0] - g[0], new_g[1] - g[1]];
            g = new_g;
            plane.move_to(bfgs, x[0], x[1]);
            plane.extend("BFGS trail", x[0], x[1]);
            table.set_real(2, 0, step_s[0]);
            table.set_real(2, 1, step_s[1]);
            table.set_real(3, 0, change_y[0]);
            table.set_real(3, 1, change_y[1]);
            if update(&mut h, &step_s, &change_y) {
                show_h(table, &h);
            } else {
                t.note("yᵀs is not positive: keep H as it is");
            }
            chart.add("BFGS", step, slope_digits(&g));
            if g[0] * g[0] + g[1] * g[1] < limit {
                bfgs_running = false;
                plane.mark(bfgs, "done");
                t.set("BFGS stopped after", step);
            }
        }
        if descent_running {
            let p = [-sd_g[0], -sd_g[1]];
            let alpha = line_search(s, &sd, &sd_g, &p);
            sd = [sd[0] + alpha * p[0], sd[1] + alpha * p[1]];
            sd_g = gradient(s, sd[0], sd[1]);
            plane.move_to(descent, sd[0], sd[1]);
            plane.extend("descent trail", sd[0], sd[1]);
            chart.add("steepest descent", step, slope_digits(&sd_g));
            if sd_g[0] * sd_g[0] + sd_g[1] * sd_g[1] < limit {
                descent_running = false;
                plane.mark(descent, "done");
                t.set("steepest descent stopped after", step);
            }
        }
    }

    if bfgs_running || descent_running {
        t.note(format!("Reached the steps limit, {max_steps}"));
    }
    x
}

pub fn run(input: &Json, t: &Tracer) {
    let s = Surface { valley: input["surface"][0].as_f64(), bend: input["surface"][1].as_f64() };
    let mut plane = t.plane("landscape", &input["plane"]);
    plane.set_field(41, 41, |x, y| fmath::log(1.0 + value(&s, x, y)), false);
    let answer = plane.add_with(1.0, s.bend, "minimum", "diamond");
    plane.mark(answer, "target");
    t.legend("path", "BFGS");
    t.legend("visited", "Steepest descent");
    t.note("The colours show log(1 + f); the diamond is the minimum");
    let mut table = t.table("BFGS", &["H row 1", "H row 2", "step s", "gradient change y"], &["x", "y"]);
    let chart = t.plot("slope", &["steepest descent", "BFGS"], "step", "log₁₀ of the slope");
    race(
        &mut plane,
        &mut table,
        &chart,
        t,
        &s,
        (
            &[input["start"][0].as_f64(), input["start"][1].as_f64()],
            input["tolerance"].as_f64(),
            input["max_steps"].as_i64(),
        ),
    );
}
