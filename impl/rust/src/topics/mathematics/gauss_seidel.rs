//! Jacobi and Gauss-Seidel iteration: solve Ax = b by solving each equation for its own unknown, over and over.
//!
//! Equation i gives x_i = (b_i − Σ_(j≠i) a_ij·x_j) / a_ii. Jacobi computes every new x_i from the previous
//! sweep's values; Gauss-Seidel uses each new value as soon as it has it, so later equations in the same
//! sweep already see it. Both converge when the matrix is strictly diagonally dominant, and Gauss-Seidel
//! also whenever it is symmetric positive definite; Gauss-Seidel is usually about twice as fast.

use algoviz::prelude::*;

const JACOBI: usize = 0; // the columns of the table of unknowns
const GAUSS_SEIDEL: usize = 1;
const NAMES: [&str; 2] = ["Jacobi", "Gauss-Seidel"];

type Matrix = Vec<Vec<f64>>;
type Vector = Vec<f64>;

/// The largest |b_i − (Ax)_i|: how far x is from satisfying the worst of the equations.
fn residual(a: &Matrix, b: &Vector, x: &Vector) -> f64 {
    let mut worst: f64 = 0.0;
    for i in 0..b.len() {
        let mut total = b[i];
        for j in 0..b.len() {
            total -= a[i][j] * x[j];
        }
        worst = worst.max(total.abs());
    }
    worst
}

/// One Jacobi sweep: every new value is computed from the old ones, and only then are they all written.
fn jacobi_sweep(a: &Matrix, b: &Vector, x: &mut TracedGrid) -> Vector {
    let n = b.len();
    let mut next = vec![0.0; n];
    for i in 0..n {
        let mut total = b[i];
        for j in 0..n {
            if j != i {
                let known = x.get_real(j, JACOBI); // last sweep's value, even if x_j has a new one already
                total -= a[i][j] * known;
            }
        }
        next[i] = total / a[i][i];
    }
    for i in 0..n {
        x.set_real(i, JACOBI, next[i]);
    }
    next
}

/// One Gauss-Seidel sweep: each new value is written at once, and the equations after it use it.
fn gauss_seidel_sweep(a: &Matrix, b: &Vector, x: &mut TracedGrid, plane: Option<&TracedPlane>) -> Vector {
    let n = b.len();
    let mut next = vec![0.0; n];
    for i in 0..n {
        let mut total = b[i];
        for j in 0..n {
            if j != i {
                let known = x.get_real(j, GAUSS_SEIDEL); // the newest value of x_j
                total -= a[i][j] * known;
            }
        }
        next[i] = total / a[i][i];
        x.set_real(i, GAUSS_SEIDEL, next[i]);
        if let Some(plane) = plane {
            // one unknown changes at a time: a step parallel to an axis
            plane.extend("Gauss-Seidel", x.real_value(0, GAUSS_SEIDEL), x.real_value(1, GAUSS_SEIDEL));
        }
    }
    next
}

/// When to stop: every equation satisfied to within `tolerance`, or `max_iterations` sweeps.
struct Limits {
    tolerance: f64,
    max_iterations: i64,
}

/// Run both methods side by side from the values in x, until each satisfies every equation to within
/// tolerance or max_iterations sweeps have been made. Return the sweeps each needed, or nothing if it did not converge.
fn iterate(
    (a, b): (&Matrix, &Vector),
    x: &mut TracedGrid,
    chart: &TracedPlot,
    plane: Option<&TracedPlane>,
    limits: &Limits,
    t: &Tracer,
) -> [Option<i64>; 2] {
    let n = b.len();
    let mut values: [Vector; 2] = [Vec::new(), Vec::new()];
    for method in [JACOBI, GAUSS_SEIDEL] {
        for i in 0..n {
            values[method].push(x.real_value(i, method));
        }
    }
    let mut running = [true, true];
    let mut sweeps = [None, None];
    for method in [JACOBI, GAUSS_SEIDEL] {
        chart.add(NAMES[method], 0, residual(a, b, &values[method]));
    }
    for k in 1..=limits.max_iterations {
        t.set("iteration", k);
        for method in [JACOBI, GAUSS_SEIDEL] {
            if !running[method] {
                continue;
            }
            if method == JACOBI {
                values[method] = jacobi_sweep(a, b, x);
                if let Some(plane) = plane {
                    // every unknown changes at once: a diagonal step
                    plane.extend("Jacobi", values[method][0], values[method][1]);
                }
            } else {
                values[method] = gauss_seidel_sweep(a, b, x, plane);
            }
            let error = residual(a, b, &values[method]);
            chart.add(NAMES[method], k, error);
            if error <= limits.tolerance {
                running[method] = false;
                sweeps[method] = Some(k);
                for i in 0..n {
                    x.mark(i, method, "done");
                }
                t.note(format!("{} satisfies every equation to within the tolerance after {k} sweeps", NAMES[method]));
            }
        }
        if !running[JACOBI] && !running[GAUSS_SEIDEL] {
            return sweeps;
        }
    }
    for method in [JACOBI, GAUSS_SEIDEL] {
        if running[method] {
            for i in 0..n {
                x.mark(i, method, "rejected");
            }
            t.note(format!("{} has not converged after {} sweeps", NAMES[method], limits.max_iterations));
        }
    }
    sweeps
}

/// The two ends, at the edges of the plane, of the line a·x + b·y = rhs that equation row describes.
fn equation_line(row: &Vector, rhs: f64, plane: &TracedPlane) -> Vec<(f64, f64)> {
    if row[1].abs() >= row[0].abs() {
        return vec![
            (plane.x_min(), (rhs - row[0] * plane.x_min()) / row[1]),
            (plane.x_max(), (rhs - row[0] * plane.x_max()) / row[1]),
        ];
    }
    vec![
        ((rhs - row[1] * plane.y_min()) / row[0], plane.y_min()),
        ((rhs - row[1] * plane.y_max()) / row[0], plane.y_max()),
    ]
}

pub fn run(input: &Json, t: &Tracer) {
    let matrix = &input["matrix"];
    let n = input["b"].len();
    let mut a = Matrix::new();
    let mut b = Vector::new();
    let mut rows = Vec::new();
    let mut unknowns = Vec::new();
    let mut row_labels = Vec::new();
    let mut col_labels = Vec::new();
    for i in 0..n {
        let mut row = Vector::new();
        let mut augmented = Vec::new();
        for j in 0..n {
            row.push(matrix[i][j].as_f64());
            augmented.push(matrix[i][j].clone());
        }
        augmented.push(input["b"][i].clone());
        a.push(row);
        b.push(input["b"][i].as_f64());
        rows.push(Json::Array(augmented));
        unknowns.push(format!("x{}", i + 1));
        row_labels.push(Json::from((i + 1).to_string()));
        col_labels.push(Json::from(format!("x{}", i + 1)));
    }
    col_labels.push(Json::from("b"));
    t.grid(
        "equations",
        &Json::object(vec![
            ("values", Json::Array(rows)),
            ("row_labels", Json::Array(row_labels)),
            ("col_labels", Json::Array(col_labels)),
        ]),
    );
    let mut x = t.table("x", &unknowns, &[NAMES[0], NAMES[1]]);
    let chart = t.plot("residual", &[NAMES[0], NAMES[1]], "sweep", "largest residual");
    let start = &input["start"];
    let mut plane = None;
    if n == 2 && input.contains("plane") {
        t.legend("frontier", "Jacobi");
        t.legend("path", "Gauss-Seidel");
        let p = plane.insert(t.plane("iterates", &input["plane"]));
        for i in 0..n {
            p.path(&format!("equation {}", i + 1), &equation_line(&a[i], b[i], p), false, None);
        }
        p.path("Jacobi", &[(start[0].as_f64(), start[1].as_f64())], false, "frontier");
        p.path("Gauss-Seidel", &[(start[0].as_f64(), start[1].as_f64())], false, "path");
    }
    for i in 0..n {
        for method in [JACOBI, GAUSS_SEIDEL] {
            x.set_real(i, method, start[i].as_f64());
        }
    }
    let limits = Limits { tolerance: input["tolerance"].as_f64(), max_iterations: input["max_iterations"].as_i64() };
    iterate((&a, &b), &mut x, &chart, plane.as_ref(), &limits, t);
}
