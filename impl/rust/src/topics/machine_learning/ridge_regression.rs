//! Ridge and lasso regression: least squares with a price on large coefficients, fitted for a range of prices.

use algoviz::prelude::*;

const SAMPLES: i64 = 41;

type Matrix = Vec<Vec<f64>>;
type Line = Vec<(f64, f64)>;

/// 1, x, x², ..., x^degree: a polynomial in x is a linear model in these.
fn features(x: f64, degree: usize) -> Vec<f64> {
    let mut row = vec![1.0];
    for _ in 0..degree {
        row.push(row[row.len() - 1] * x);
    }
    row
}

/// 10^exponent by repeated multiplication or division, the same way in every language.
fn power_of_ten(exponent: i64) -> f64 {
    let mut value = 1.0;
    for _ in 0..exponent {
        value *= 10.0;
    }
    for _ in 0..-exponent {
        value /= 10.0;
    }
    value
}

/// Solve a·w = b by Gaussian elimination with partial pivoting. `a` and `b` are overwritten.
fn solve(a: &mut Matrix, b: &mut [f64]) -> Vec<f64> {
    let n = b.len();
    for col in 0..n {
        let mut pivot = col;
        for r in col + 1..n {
            if a[r][col].abs() > a[pivot][col].abs() {
                pivot = r;
            }
        }
        a.swap(col, pivot);
        b.swap(col, pivot);
        for r in col + 1..n {
            let factor = a[r][col] / a[col][col];
            for c in col..n {
                a[r][c] -= factor * a[col][c];
            }
            b[r] -= factor * b[col];
        }
    }
    let mut w = vec![0.0; n];
    for r in (0..n).rev() {
        let mut total = b[r];
        for c in r + 1..n {
            total -= a[r][c] * w[c];
        }
        w[r] = total / a[r][r];
    }
    w
}

/// Minimise ½·Σ(y - w·row)² + ½·penalty·Σ w_j² (j ≥ 1) exactly, by solving (XᵀX + penalty·I')·w = Xᵀy.
/// I' is the identity with a 0 for the intercept: the intercept is not shrunk.
fn fit_ridge(rows: &Matrix, ys: &[f64], penalty: f64) -> Vec<f64> {
    let size = rows[0].len();
    let mut a = vec![vec![0.0; size]; size];
    let mut b = vec![0.0; size];
    for j in 0..size {
        for k in 0..size {
            for row in rows {
                a[j][k] += row[j] * row[k];
            }
        }
        for i in 0..rows.len() {
            b[j] += rows[i][j] * ys[i];
        }
        if j > 0 {
            a[j][j] += penalty;
        }
    }
    solve(&mut a, &mut b)
}

/// Move value towards zero by amount, stopping at zero.
fn soft_threshold(value: f64, amount: f64) -> f64 {
    if value > amount {
        return value - amount;
    }
    if value < -amount {
        return value + amount;
    }
    0.0
}

/// Minimise ½·Σ(y - w·row)² + penalty·Σ|w_j| (j ≥ 1) by coordinate descent.
/// Each coordinate in turn is set to its best value with the others held fixed; for the
/// penalised ones that is the least-squares value pulled towards zero, and exactly zero if it
/// is small. Sweeps stop when no coefficient moves by more than 1e-12.
fn fit_lasso(rows: &Matrix, ys: &[f64], penalty: f64, sweeps: i64) -> Vec<f64> {
    let size = rows[0].len();
    let mut w = vec![0.0; size];
    let mut residuals = ys.to_vec(); // what the current coefficients leave unexplained
    for _sweep in 0..sweeps {
        let mut largest: f64 = 0.0;
        for j in 0..size {
            // rho: how well column j explains what the other coefficients leave over.
            let mut rho = 0.0;
            let mut norm = 0.0;
            for i in 0..rows.len() {
                rho += rows[i][j] * (residuals[i] + rows[i][j] * w[j]);
                norm += rows[i][j] * rows[i][j];
            }
            if norm == 0.0 {
                continue;
            }
            let updated = if j == 0 { rho / norm } else { soft_threshold(rho, penalty) / norm };
            let change = updated - w[j];
            for i in 0..rows.len() {
                residuals[i] -= rows[i][j] * change;
            }
            if largest < change.abs() {
                largest = change.abs();
            }
            w[j] = updated;
        }
        if largest < 1e-12 {
            break;
        }
    }
    w
}

/// The polynomial at x, by Horner's rule.
fn evaluate(w: &[f64], x: f64) -> f64 {
    let mut value = 0.0;
    for j in (0..w.len()).rev() {
        value = value * x + w[j];
    }
    value
}

fn curve(plane: &TracedPlane, w: &[f64]) -> Line {
    let mut line = Line::new();
    for s in 0..SAMPLES {
        let x = plane.x_min() + (plane.x_max() - plane.x_min()) * s as f64 / (SAMPLES - 1) as f64;
        line.push((x, evaluate(w, x)));
    }
    line
}

/// Fit once for each penalty 10^e, from the smallest. Return the coefficients of every fit.
#[allow(clippy::too_many_arguments)]
fn regularised_fits(
    plane: &TracedPlane,
    table: &mut TracedGrid,
    chart: &TracedPlot,
    t: &Tracer,
    xs: &[f64],
    ys: &[f64],
    degree: usize,
    kind: &str,
    exponents: &[i64],
    sweeps: i64,
) -> Matrix {
    let mut rows = Matrix::new();
    for &x in xs {
        rows.push(features(x, degree));
    }
    let mut fits = Matrix::new();
    for f in 0..exponents.len() {
        let penalty = power_of_ten(exponents[f]);
        t.set("lambda", penalty);
        let w = if kind == "ridge" { fit_ridge(&rows, ys, penalty) } else { fit_lasso(&rows, ys, penalty, sweeps) };
        for j in 0..=degree {
            table.set_real(f, j, w[j]);
        }
        for j in 1..=degree {
            chart.add(&format!("w{j}"), exponents[f], w[j]);
        }
        plane.path("fit", &curve(plane, &w), false, "path");
        let mut error = 0.0;
        for i in 0..xs.len() {
            let miss = ys[i] - evaluate(&w, xs[i]);
            error += miss * miss;
        }
        t.set("training error", error / xs.len() as f64);
        fits.push(w);
    }
    fits
}

pub fn run(input: &Json, t: &Tracer) {
    t.legend("path", "Fit");
    let mut plane = t.plane("data", &input["plane"]);
    let mut xs = Vec::new();
    let mut ys = Vec::new();
    for item in input["points"].as_array() {
        plane.add(item[0].as_f64(), item[1].as_f64());
        xs.push(item[0].as_f64());
        ys.push(item[1].as_f64());
    }
    let degree = input["degree"].as_usize();
    let exponents = input["exponents"].as_i64_vec();
    let row_labels: Vec<String> = exponents.iter().map(|e| format!("10^{e}")).collect();
    let col_labels: Vec<String> = (0..=degree).map(|j| format!("w{j}")).collect();
    let mut table = t.table("coefficients", &row_labels, &col_labels);
    let series: Vec<String> = (1..=degree).map(|j| format!("w{j}")).collect();
    let chart = t.plot("shrinkage", &series, "log10 lambda", "coefficient");
    let kind = input["kind"].as_str();
    t.set("penalty", kind);
    regularised_fits(&plane, &mut table, &chart, t, &xs, &ys, degree, kind, &exponents, input["sweeps"].as_i64());
}
