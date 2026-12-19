//! Newton's method for minimization: model the function by its quadratic bowl and jump to the bottom.
//!
//! At each point take the gradient g and the Hessian H (the second derivatives) and solve
//! H·d = −g for the step d. Near a minimum this squares the error at every step. Where H is not
//! positive definite the bowl is a saddle or a cap and the jump goes the wrong way; the damped
//! version then adds a multiple of the identity to H, and halves the step until f goes down.

use algoviz::prelude::*;

const LN10: f64 = std::f64::consts::LN_10;
const MAX_HALVINGS: i64 = 30;

/// A surface is [well, pull, valley, bend]:
/// f = well·(x² − 1)² + pull·(x − 1)² + valley·(y − bend·x²)²
/// a double well in x, a pull towards x = 1, and a valley along the curve y = bend·x².
struct Surface {
    well: f64,
    pull: f64,
    valley: f64,
    bend: f64,
}

/// The function to minimise. Lower is better.
fn value(s: &Surface, x: f64, y: f64) -> f64 {
    let w = x * x - 1.0;
    let r = y - s.bend * x * x;
    s.well * w * w + s.pull * (x - 1.0) * (x - 1.0) + s.valley * r * r
}

/// The first derivatives: which way and how steeply f rises.
fn gradient(s: &Surface, x: f64, y: f64) -> (f64, f64) {
    let r = y - s.bend * x * x;
    let gx = 4.0 * s.well * x * (x * x - 1.0) + 2.0 * s.pull * (x - 1.0) - 4.0 * s.valley * s.bend * x * r;
    let gy = 2.0 * s.valley * r;
    (gx, gy)
}

/// The second derivatives (hxx, hxy, hyy): how the slope itself changes. H is symmetric.
fn hessian(s: &Surface, x: f64, y: f64) -> (f64, f64, f64) {
    let r = y - s.bend * x * x;
    let hxx = s.well * (12.0 * x * x - 4.0) + 2.0 * s.pull - 4.0 * s.valley * s.bend * r
        + 8.0 * s.valley * s.bend * s.bend * x * x;
    let hxy = -4.0 * s.valley * s.bend * x;
    let hyy = 2.0 * s.valley;
    (hxx, hxy, hyy)
}

/// What the quadratic model looks like, from the signs of det H and hxx.
fn shape(hxx: f64, hxy: f64, hyy: f64) -> &'static str {
    let det = hxx * hyy - hxy * hxy;
    if det > 0.0 {
        return if hxx > 0.0 { "positive definite: a bowl" } else { "negative definite: a cap" };
    }
    if det < 0.0 { "indefinite: a saddle" } else { "singular: a trough" }
}

/// log₁₀ of the length of the gradient, from its square, so that no square root is needed.
fn slope_digits(gx: f64, gy: f64) -> f64 {
    let gg = (gx * gx + gy * gy).max(1e-32);
    fmath::log(gg) / (2.0 * LN10)
}

fn clamp(v: f64, low: f64, high: f64) -> f64 {
    v.max(low).min(high)
}

fn show(table: &mut TracedGrid, row: usize, a: f64, b: f64) {
    table.set_real(row, 0, a);
    table.set_real(row, 1, b);
}

/// Where the race starts and how it is run.
struct Race {
    start_x: f64,
    start_y: f64,
    damped: bool,
    rate: f64,
    tolerance: f64,
    max_steps: i64,
}

/// Newton's method and gradient descent from the same start, a step each in turn. Returns Newton's point.
fn race(
    plane: &mut TracedPlane,
    table: &mut TracedGrid,
    chart: &TracedPlot,
    t: &Tracer,
    s: &Surface,
    settings: &Race,
) -> (f64, f64) {
    let Race { start_x, start_y, damped, rate, tolerance, max_steps } = *settings;
    let limit = tolerance * tolerance; // compare squared lengths, so no square root is needed
    let mut x = start_x;
    let mut y = start_y;
    let newton = plane.add_with(x, y, "Newton", "dot");
    plane.path("Newton trail", &[(x, y)], false, "path");
    let mut gd_x = start_x;
    let mut gd_y = start_y;
    let descent = plane.add_with(gd_x, gd_y, "gradient descent", "dot");
    plane.path("descent trail", &[(gd_x, gd_y)], false, "visited");
    let (mut gx, mut gy) = gradient(s, x, y);
    chart.add("Newton", 0, slope_digits(gx, gy));
    chart.add("gradient descent", 0, slope_digits(gx, gy));
    let mut newton_running = gx * gx + gy * gy >= limit;
    let mut descent_running = newton_running;

    for step in 1..=max_steps {
        if !newton_running && !descent_running {
            break;
        }
        t.set("step", step);
        if newton_running {
            plane.probe(newton);
            (gx, gy) = gradient(s, x, y);
            let (hxx, hxy, hyy) = hessian(s, x, y);
            show(table, 0, gx, gy);
            show(table, 1, hxx, hxy);
            show(table, 2, hxy, hyy);
            t.set("Hessian", shape(hxx, hxy, hyy));
            // Damping: shift H by a multiple of the identity until it is a bowl.
            let mut shift = 0.0;
            if damped {
                while !(hxx + shift > 0.0 && (hxx + shift) * (hyy + shift) - hxy * hxy > 0.0) {
                    shift = if shift == 0.0 { 1.0 } else { 2.0 * shift };
                }
                t.set("shift", shift);
            }
            let a = hxx + shift;
            let d = hyy + shift;
            let det = a * d - hxy * hxy;
            if det == 0.0 {
                t.note("The Hessian is singular: H·d = −g has no single solution");
                newton_running = false;
            } else {
                // Solve H·d = −g by Cramer's rule.
                let dx = -(d * gx - hxy * gy) / det;
                let dy = -(a * gy - hxy * gx) / det;
                show(table, 3, dx, dy);
                let mut alpha = 1.0;
                if damped {
                    // halve the step until f goes down
                    let here = value(s, x, y);
                    let mut halvings = 0;
                    while value(s, x + alpha * dx, y + alpha * dy) > here && halvings < MAX_HALVINGS {
                        alpha /= 2.0;
                        halvings += 1;
                    }
                    t.set("step length", alpha);
                }
                let nx = clamp(x + alpha * dx, plane.x_min(), plane.x_max());
                let ny = clamp(y + alpha * dy, plane.y_min(), plane.y_max());
                plane.path("Newton step", &[(x, y), (nx, ny)], false, "frontier");
                x = nx;
                y = ny;
                plane.move_to(newton, x, y);
                plane.extend("Newton trail", x, y);
                (gx, gy) = gradient(s, x, y);
                chart.add("Newton", step, slope_digits(gx, gy));
                if gx * gx + gy * gy < limit {
                    newton_running = false;
                    plane.path("Newton step", &[], false, None);
                    let (cxx, cxy, cyy) = hessian(s, x, y);
                    t.set("Hessian", shape(cxx, cxy, cyy));
                    plane.mark(newton, if cxx * cyy - cxy * cxy > 0.0 && cxx > 0.0 { "done" } else { "rejected" });
                    t.set("Newton stopped after", step);
                }
            }
        }
        if descent_running {
            (gx, gy) = gradient(s, gd_x, gd_y);
            gd_x = clamp(gd_x - rate * gx, plane.x_min(), plane.x_max());
            gd_y = clamp(gd_y - rate * gy, plane.y_min(), plane.y_max());
            plane.move_to(descent, gd_x, gd_y);
            plane.extend("descent trail", gd_x, gd_y);
            (gx, gy) = gradient(s, gd_x, gd_y);
            chart.add("gradient descent", step, slope_digits(gx, gy));
            if gx * gx + gy * gy < limit {
                descent_running = false;
                plane.mark(descent, "done");
                t.set("gradient descent stopped after", step);
            }
        }
    }

    if newton_running || descent_running {
        t.note(format!("Reached the steps limit, {max_steps}"));
    }
    (x, y)
}

pub fn run(input: &Json, t: &Tracer) {
    let given = &input["surface"];
    let s = Surface {
        well: given[0].as_f64(),
        pull: given[1].as_f64(),
        valley: given[2].as_f64(),
        bend: given[3].as_f64(),
    };
    let mut plane = t.plane("landscape", &input["plane"]);
    plane.set_field(41, 41, |x, y| fmath::log(1.0 + value(&s, x, y)), false);
    t.legend("path", "Newton's method");
    t.legend("visited", "Gradient descent");
    t.legend("frontier", "Newton step");
    t.legend("done", "Minimum");
    t.legend("rejected", "Not a minimum");
    t.note("The colours show log(1 + f), so that the floor of a deep valley stands out");
    let mut table = t.table("Newton", &["gradient g", "Hessian row 1", "Hessian row 2", "step d"], &["x", "y"]);
    let chart = t.plot("slope", &["gradient descent", "Newton"], "step", "log₁₀ of the slope");
    let settings = Race {
        start_x: input["start"][0].as_f64(),
        start_y: input["start"][1].as_f64(),
        damped: input["damped"].as_bool(),
        rate: input["rate"].as_f64(),
        tolerance: input["tolerance"].as_f64(),
        max_steps: input["max_steps"].as_i64(),
    };
    race(&mut plane, &mut table, &chart, t, &s, &settings);
}
