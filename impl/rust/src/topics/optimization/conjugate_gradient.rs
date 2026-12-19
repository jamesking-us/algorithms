//! Conjugate gradient: solve A·x = b for a symmetric positive definite A, raced against steepest descent.
//!
//! Solving A·x = b is the same as minimising f(x) = ½·xᵀ·A·x − bᵀ·x: its gradient is A·x − b, so
//! the residual r = b − A·x points straight downhill and is zero exactly at the solution.

use algoviz::prelude::*;

type Vec2 = [f64; 2];
type Mat = [Vec2; 2];

/// The matrix-vector product A·v.
fn times(a: &Mat, v: &Vec2) -> Vec2 {
    [a[0][0] * v[0] + a[0][1] * v[1], a[1][0] * v[0] + a[1][1] * v[1]]
}

fn dot(u: &Vec2, v: &Vec2) -> f64 {
    u[0] * v[0] + u[1] * v[1]
}

/// f(x) = ½·xᵀ·A·x − bᵀ·x, the bowl both methods go down.
fn energy(a: &Mat, b: &Vec2, x: f64, y: f64) -> f64 {
    let v = [x, y];
    0.5 * dot(&v, &times(a, &v)) - dot(b, &v)
}

/// r = b − A·x: how far A·x is from b, and the downhill direction.
fn residual(a: &Mat, b: &Vec2, x: &Vec2) -> Vec2 {
    let ax = times(a, x);
    [b[0] - ax[0], b[1] - ax[1]]
}

fn show(vectors: &mut TracedGrid, row: usize, v: &Vec2) {
    vectors.set_real(row, 0, v[0]);
    vectors.set_real(row, 1, v[1]);
}

/// The system A·x = b, where both walks start, and when they stop.
struct Problem {
    a: Mat,
    b: Vec2,
    start: Vec2,
    tolerance: f64,
    max_steps: i64,
}

/// Run both methods from the same start, one step each in turn, until the residual is below the tolerance.
fn race(plane: &mut TracedPlane, vectors: &mut TracedGrid, chart: &TracedPlot, t: &Tracer, problem: &Problem) {
    let Problem { a, b, start, tolerance, max_steps } = problem;
    let limit = tolerance * tolerance; // compare squared lengths, so no square root is needed

    // Conjugate gradient: the first direction is the residual itself.
    let mut x = *start;
    let mut r = residual(a, b, &x);
    let mut p = r;
    let mut rr = dot(&r, &r);
    show(vectors, 0, &x);
    show(vectors, 1, &r);
    show(vectors, 2, &p);
    let cg = plane.add_with(x[0], x[1], "conjugate gradient", "dot");
    plane.path("conjugate gradient trail", &[(x[0], x[1])], false, "tree");
    chart.add("conjugate gradient", 0, rr);

    // Steepest descent: always along the residual, as far as the bowl keeps going down.
    let mut sd_x = *start;
    let mut sd_r = residual(a, b, &sd_x);
    let mut sd_rr = dot(&sd_r, &sd_r);
    let sd = plane.add_with(sd_x[0], sd_x[1], "steepest descent", "dot");
    plane.path("steepest descent trail", &[(sd_x[0], sd_x[1])], false, "active");
    chart.add("steepest descent", 0, sd_rr);

    let mut cg_running = rr >= limit;
    let mut sd_running = sd_rr >= limit;
    for step in 1..=*max_steps {
        if !cg_running && !sd_running {
            break;
        }
        t.set("step", step);
        if cg_running {
            let ap = times(a, &p);
            // Go along p to the lowest point of the bowl on that line.
            let alpha = rr / dot(&p, &ap);
            t.set("alpha", alpha);
            plane.path("direction", &[(x[0], x[1]), (x[0] + alpha * p[0], x[1] + alpha * p[1])], false, "frontier");
            x = [x[0] + alpha * p[0], x[1] + alpha * p[1]];
            r = [r[0] - alpha * ap[0], r[1] - alpha * ap[1]];
            show(vectors, 0, &x);
            show(vectors, 1, &r);
            plane.move_to(cg, x[0], x[1]);
            plane.extend("conjugate gradient trail", x[0], x[1]);
            let rr_next = dot(&r, &r);
            chart.add("conjugate gradient", step, rr_next);
            if rr_next < limit {
                cg_running = false;
                plane.mark(cg, "done");
                plane.path("direction", &[], false, None);
                t.set("conjugate gradient solved after", step);
            } else {
                // The next direction: the new residual plus a share of the old direction, chosen so that
                // the two are conjugate (pᵀ·A·p_next = 0) and no later step undoes the progress made along p.
                let beta = rr_next / rr;
                t.set("beta", beta);
                p = [r[0] + beta * p[0], r[1] + beta * p[1]];
                show(vectors, 2, &p);
                rr = rr_next;
            }
        }
        if sd_running {
            let ar = times(a, &sd_r);
            let alpha = sd_rr / dot(&sd_r, &ar);
            sd_x = [sd_x[0] + alpha * sd_r[0], sd_x[1] + alpha * sd_r[1]];
            sd_r = [sd_r[0] - alpha * ar[0], sd_r[1] - alpha * ar[1]];
            sd_rr = dot(&sd_r, &sd_r);
            plane.move_to(sd, sd_x[0], sd_x[1]);
            plane.extend("steepest descent trail", sd_x[0], sd_x[1]);
            chart.add("steepest descent", step, sd_rr);
            if sd_rr < limit {
                sd_running = false;
                plane.mark(sd, "done");
                t.set("steepest descent solved after", step);
            }
        }
    }

    if cg_running || sd_running {
        t.note(format!("Reached the steps limit, {max_steps}"));
    }
}

pub fn run(input: &Json, t: &Tracer) {
    let m = &input["matrix"];
    let a: Mat = [[m[0][0].as_f64(), m[0][1].as_f64()], [m[1][0].as_f64(), m[1][1].as_f64()]];
    let b: Vec2 = [input["rhs"][0].as_f64(), input["rhs"][1].as_f64()];
    let mut plane = t.plane("landscape", &input["plane"]);
    plane.set_field(41, 41, |x, y| energy(&a, &b, x, y), false);
    // The exact answer, by Cramer's rule, so the reader can see where both walks are going.
    let det = a[0][0] * a[1][1] - a[0][1] * a[1][0];
    let answer = plane.add_with(
        (b[0] * a[1][1] - a[0][1] * b[1]) / det,
        (a[0][0] * b[1] - b[0] * a[1][0]) / det,
        "solution",
        "diamond",
    );
    plane.mark(answer, "target");
    t.legend("frontier", "Search direction");
    t.legend("tree", "Conjugate gradient");
    t.legend("active", "Steepest descent");
    t.note("Solving A·x = b is going down the bowl ½·xᵀAx − bᵀx; the residual b − A·x points downhill");
    let mut vectors = t.table("conjugate gradient", &["x", "residual r", "direction p"], &["1", "2"]);
    let chart =
        t.plot("residual", &["conjugate gradient", "steepest descent"], "step", "squared length of the residual");
    let problem = Problem {
        a,
        b,
        start: [input["start"][0].as_f64(), input["start"][1].as_f64()],
        tolerance: input["tolerance"].as_f64(),
        max_steps: input["max_steps"].as_i64(),
    };
    race(&mut plane, &mut vectors, &chart, t, &problem);
}
