//! Lagrange multipliers: minimise f(x, y) on the curve g(x, y) = 0 by Newton's method on the Lagrangian.
//!
//! At a constrained minimum the contour line of f through the point touches the constraint curve,
//! so the two gradients are parallel: ∇f = λ·∇g for some number λ, the multiplier. Together with
//! g = 0 that is three equations in x, y and λ. They say the Lagrangian L = f − λ·g is flat in all
//! three directions, and Newton's method solves them: a 3-by-3 linear system per step.

use algoviz::prelude::*;

const LN10: f64 = std::f64::consts::LN_10;
const RING: i64 = 48; // corners of the polygons drawn for circles and ellipses
const ARROW: f64 = 0.25; // gradients are drawn this many times their length

type Positions = Vec<(f64, f64)>;
type Row = [f64; 3];
type Matrix = [Row; 3];

/// f = (x − a)² + stretch·(y − b)², from "objective": [a, b, stretch]: elliptical contour lines round (a, b).
struct Objective {
    a: f64,
    b: f64,
    stretch: f64,
}

/// g = curve·(x² + y²) + u·x + v·y − w, from "constraint": [curve, u, v, w]: a circle, or a line if curve is 0.
struct Constraint {
    curve: f64,
    u: f64,
    v: f64,
    w: f64,
}

/// The square root by Newton's iteration, written out so that all four languages get the same digits.
///
/// Starting above the root, each step at least halves the distance to it, and 60 steps are plenty
/// for the sizes met here. In your own code, call the library's sqrt.
fn square_root(value: f64) -> f64 {
    if value <= 0.0 {
        return 0.0;
    }
    let mut root = (value + 1.0) / 2.0; // never below the true root
    for _ in 0..60 {
        root = (root + value / root) / 2.0;
    }
    root
}

fn f_value(o: &Objective, x: f64, y: f64) -> f64 {
    (x - o.a) * (x - o.a) + o.stretch * (y - o.b) * (y - o.b)
}

fn f_gradient(o: &Objective, x: f64, y: f64) -> (f64, f64) {
    (2.0 * (x - o.a), 2.0 * o.stretch * (y - o.b))
}

fn g_value(c: &Constraint, x: f64, y: f64) -> f64 {
    c.curve * (x * x + y * y) + c.u * x + c.v * y - c.w
}

fn g_gradient(c: &Constraint, x: f64, y: f64) -> (f64, f64) {
    (2.0 * c.curve * x + c.u, 2.0 * c.curve * y + c.v)
}

/// The determinant of a 3-by-3 matrix, expanded along the first row.
fn det3(m: &Matrix) -> f64 {
    m[0][0] * (m[1][1] * m[2][2] - m[1][2] * m[2][1]) - m[0][1] * (m[1][0] * m[2][2] - m[1][2] * m[2][0])
        + m[0][2] * (m[1][0] * m[2][1] - m[1][1] * m[2][0])
}

/// Solve m·d = rhs by Cramer's rule; nothing if m is singular.
fn solve3(m: &Matrix, rhs: &Row) -> Option<Row> {
    let det = det3(m);
    if det == 0.0 {
        return None;
    }
    let mut answer = [0.0; 3];
    for (col, value) in answer.iter_mut().enumerate() {
        let mut swapped = *m;
        for r in 0..3 {
            swapped[r][col] = rhs[r];
        }
        *value = det3(&swapped) / det;
    }
    Some(answer)
}

/// Points along g = 0: a circle, or a line long enough to cross the plane.
fn constraint_curve(plane: &TracedPlane, con: &Constraint, ring: &Positions) -> Positions {
    let mut out = Vec::new();
    if con.curve != 0.0 {
        let cx = -con.u / (2.0 * con.curve);
        let cy = -con.v / (2.0 * con.curve);
        let r = square_root(con.w / con.curve + cx * cx + cy * cy);
        for &(c, s) in ring {
            out.push((cx + r * c, cy + r * s));
        }
        return out;
    }
    // u·x + v·y = w: the point nearest the origin, then far along the line both ways.
    let n2 = con.u * con.u + con.v * con.v;
    let px = con.u * con.w / n2;
    let py = con.v * con.w / n2;
    let reach = (plane.x_max() - plane.x_min() + plane.y_max() - plane.y_min()) / square_root(n2);
    out.push((px - reach * con.v, py + reach * con.u));
    out.push((px + reach * con.v, py - reach * con.u));
    out
}

/// The contour line f = level: an ellipse round (a, b).
fn level_set(o: &Objective, level: f64, ring: &Positions) -> Positions {
    let rx = square_root(level);
    let ry = square_root(level / o.stretch);
    ring.iter().map(|&(c, s)| (o.a + rx * c, o.b + ry * s)).collect()
}

/// Where Newton's method starts and when it stops.
struct Settings {
    start_x: f64,
    start_y: f64,
    tolerance: f64,
    max_steps: i64,
}

/// Newton's method on ∇L = 0, where L = f − λ·g. Returns x, y and λ.
fn newton_lagrange(
    plane: &mut TracedPlane,
    table: &mut TracedGrid,
    chart: &TracedPlot,
    t: &Tracer,
    (obj, con): (&Objective, &Constraint),
    settings: &Settings,
    ring: &Positions,
) -> (f64, f64, f64) {
    let Settings { start_x, start_y, tolerance, max_steps } = *settings;
    let curve = con.curve;
    let stretch = obj.stretch;
    let mut x = start_x;
    let mut y = start_y;
    // The first multiplier: the λ that brings λ·∇g closest to ∇f at the start (least squares).
    let (fx, fy) = f_gradient(obj, x, y);
    let (gx, gy) = g_gradient(con, x, y);
    let gg = gx * gx + gy * gy;
    let mut lam = if gg > 0.0 { (fx * gx + fy * gy) / gg } else { 0.0 };
    let point = plane.add_with(x, y, "x", "dot");
    plane.path("trail", &[(x, y)], false, "path");
    for step in 0..=max_steps {
        let (fx, fy) = f_gradient(obj, x, y);
        let (gx, gy) = g_gradient(con, x, y);
        let g = g_value(con, x, y);
        // ∇L: how far from flat the Lagrangian is. All three parts are zero at a solution.
        let lx = fx - lam * gx;
        let ly = fy - lam * gy;
        table.set_real(0, 0, x);
        table.set_real(0, 1, y);
        table.set_real(0, 2, lam);
        table.set_real(1, 0, lx);
        table.set_real(1, 1, ly);
        table.set_real(1, 2, -g);
        plane.path("level set of f", &level_set(obj, f_value(obj, x, y), ring), true, "frontier");
        plane.path("∇f", &[(x, y), (x + ARROW * fx, y + ARROW * fy)], false, "active");
        plane.path("λ·∇g", &[(x, y), (x + ARROW * lam * gx, y + ARROW * lam * gy)], false, "pivot");
        t.set("∇f × ∇g", fx * gy - fy * gx);
        let residual = lx * lx + ly * ly + g * g;
        chart.add("residual", step, fmath::log(residual.max(1e-32)) / (2.0 * LN10));
        if residual < tolerance * tolerance {
            t.set("steps", step);
            // Second-order check: is f curving up or down along the constraint? Walk along its tangent.
            let tx = -gy;
            let ty = gx;
            let bend = 2.0 * (1.0 - lam * curve) * tx * tx + 2.0 * (stretch - lam * curve) * ty * ty;
            if bend > 0.0 {
                plane.mark(point, "done");
                t.note("∇f = λ·∇g and g = 0, and f curves up along the constraint: a constrained minimum");
            } else {
                plane.mark(point, "rejected");
                t.note("∇f = λ·∇g and g = 0, but f curves down along the constraint: this is not a minimum");
            }
            return (x, y, lam);
        }
        if step == max_steps {
            break;
        }
        t.set("step", step + 1);
        // The Jacobian of (Lx, Ly, −g) with respect to (x, y, λ).
        let jacobian: Matrix =
            [[2.0 - lam * 2.0 * curve, 0.0, -gx], [0.0, 2.0 * stretch - lam * 2.0 * curve, -gy], [-gx, -gy, 0.0]];
        let Some(d) = solve3(&jacobian, &[-lx, -ly, g]) else {
            t.note("The Newton system is singular here: stop");
            return (x, y, lam);
        };
        x += d[0];
        y += d[1];
        lam += d[2];
        if !(plane.x_min() <= x && x <= plane.x_max() && plane.y_min() <= y && y <= plane.y_max()) {
            t.note("Newton's step has left the map: this start is too far from a solution");
            return (x, y, lam);
        }
        plane.move_to(point, x, y);
        plane.extend("trail", x, y);
    }
    t.note(format!("Reached the steps limit, {max_steps}"));
    (x, y, lam)
}

pub fn run(input: &Json, t: &Tracer) {
    let o = &input["objective"];
    let c = &input["constraint"];
    let obj = Objective { a: o[0].as_f64(), b: o[1].as_f64(), stretch: o[2].as_f64() };
    let con = Constraint { curve: c[0].as_f64(), u: c[1].as_f64(), v: c[2].as_f64(), w: c[3].as_f64() };
    let mut plane = t.plane("landscape", &input["plane"]);
    plane.set_field(41, 41, |x, y| f_value(&obj, x, y), false);
    let mut ring: Positions = Vec::new();
    for k in 0..RING {
        ring.push((
            fmath::cos(2.0 * fmath::PI * k as f64 / RING as f64),
            fmath::sin(2.0 * fmath::PI * k as f64 / RING as f64),
        ));
    }
    t.legend("tree", "Constraint g = 0");
    t.legend("frontier", "Contour line of f");
    t.legend("active", "∇f");
    t.legend("pivot", "λ·∇g");
    t.legend("done", "Constrained minimum");
    t.legend("rejected", "Not a minimum");
    plane.path("g = 0", &constraint_curve(&plane, &con, &ring), con.curve != 0.0, "tree");
    let centre = plane.add_with(obj.a, obj.b, "lowest f", "diamond");
    plane.mark(centre, "target");
    let mut table = t.table("Newton on the Lagrangian", &["x, y, λ", "∇L"], &["x", "y", "λ"]);
    let chart = t.plot("residual", &["residual"], "step", "log₁₀ of |∇L|");
    let settings = Settings {
        start_x: input["start"][0].as_f64(),
        start_y: input["start"][1].as_f64(),
        tolerance: input["tolerance"].as_f64(),
        max_steps: input["max_steps"].as_i64(),
    };
    newton_lagrange(&mut plane, &mut table, &chart, t, (&obj, &con), &settings, &ring);
}
