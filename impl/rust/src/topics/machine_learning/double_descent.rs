//! Double descent: test error falls, peaks where the model can just fit the training points, then falls again.
//!
//! Noisy samples of a curve are fitted with the first p Legendre polynomials, for growing p. Each fit is the
//! least-squares solution of smallest norm: with fewer features than points that is ordinary least squares,
//! with more it is the interpolating fit with the smallest weights. It is found by solving the regularised
//! normal equations with a ridge term so small that it only decides between the interpolating fits.

use algoviz::prelude::*;

type Vector = Vec<f64>;
type Matrix = Vec<Vector>;

/// The curve the data are noisy samples of.
fn target(x: f64) -> f64 {
    fmath::sin(3.0 * x)
}

/// The first `count` Legendre polynomials at x, by their three-term recurrence.
fn legendre(x: f64, count: usize) -> Vector {
    let mut values = vec![1.0, x];
    for k in 1..count.max(1) - 1 {
        let kf = k as f64;
        values.push(((2 * k + 1) as f64 * x * values[k] - kf * values[k - 1]) / (kf + 1.0));
    }
    values.resize(count, 0.0);
    values
}

/// Solve a·x = b by Gaussian elimination with partial pivoting. `a` and `b` are overwritten.
fn solve(a: &mut Matrix, b: &mut Vector) -> Vector {
    let n = b.len();
    for column in 0..n {
        let mut pivot = column;
        for row in column + 1..n {
            if a[row][column].abs() > a[pivot][column].abs() {
                pivot = row;
            }
        }
        a.swap(column, pivot);
        b.swap(column, pivot);
        for row in column + 1..n {
            let factor = a[row][column] / a[column][column];
            for k in column..n {
                a[row][k] -= factor * a[column][k];
            }
            b[row] -= factor * b[column];
        }
    }
    let mut x = vec![0.0; n];
    for row in (0..n).rev() {
        let mut total = b[row];
        for k in row + 1..n {
            total -= a[row][k] * x[k];
        }
        x[row] = total / a[row][row];
    }
    x
}

/// The weights w minimising |features·w - ys|² + ridge·|w|².
///
/// As the ridge goes to zero this is the least-squares fit of smallest norm. With no more features than
/// points, solve the p by p system (FᵀF + ridge·I)·w = Fᵀy. With more, solve the n by n system
/// (F·Fᵀ + ridge·I)·a = y and take w = Fᵀa: the same w, from a smaller and better-behaved system.
fn fit(features: &Matrix, ys: &[f64], ridge: f64) -> Vector {
    let n = ys.len();
    let p = features[0].len();
    if p <= n {
        let mut gram = vec![vec![0.0; p]; p];
        let mut right = vec![0.0; p];
        for i in 0..p {
            for j in 0..p {
                let mut total = 0.0;
                for k in 0..n {
                    total += features[k][i] * features[k][j];
                }
                gram[i][j] = total;
            }
            gram[i][i] += ridge;
            let mut total = 0.0;
            for k in 0..n {
                total += features[k][i] * ys[k];
            }
            right[i] = total;
        }
        return solve(&mut gram, &mut right);
    }
    let mut gram = vec![vec![0.0; n]; n];
    for i in 0..n {
        for j in 0..n {
            let mut total = 0.0;
            for k in 0..p {
                total += features[i][k] * features[j][k];
            }
            gram[i][j] = total;
        }
        gram[i][i] += ridge;
    }
    let mut right = ys.to_vec();
    let a = solve(&mut gram, &mut right);
    let mut weights = Vec::new();
    for k in 0..p {
        let mut total = 0.0;
        for i in 0..n {
            total += features[i][k] * a[i];
        }
        weights.push(total);
    }
    weights
}

fn predict(weights: &[f64], x: f64) -> f64 {
    let basis = legendre(x, weights.len());
    let mut total = 0.0;
    for k in 0..weights.len() {
        total += weights[k] * basis[k];
    }
    total
}

fn mean_squared_error(weights: &[f64], xs: &[f64], ys: &[f64]) -> f64 {
    let mut total = 0.0;
    for k in 0..xs.len() {
        let gap = predict(weights, xs[k]) - ys[k];
        total += gap * gap;
    }
    total / xs.len() as f64
}

/// An error in thousandths, to the nearest whole one: small errors would otherwise print with an exponent.
fn thousandths(x: f64) -> i64 {
    (x * 1000.0 + 0.5) as i64
}

fn clamp(value: f64, low: f64, high: f64) -> f64 {
    if value < low {
        low
    } else if value > high {
        high
    } else {
        value
    }
}

pub fn run(input: &Json, t: &Tracer) {
    let count = input["points"].as_i64();
    let noise = input["noise"].as_f64();
    let ridge = input["ridge"].as_f64();
    let sizes = input["sizes"].as_i64_vec();
    let mut prng = Prng::new(input["seed"].as_u64());
    // Training points evenly spaced, each a sample of the curve plus noise.
    let mut xs = Vec::new();
    let mut ys = Vec::new();
    for k in 0..count {
        let x = if count > 1 { -0.95 + 1.9 * k as f64 / (count - 1) as f64 } else { 0.0 };
        let bump = prng.next_gaussian();
        xs.push(x);
        ys.push(target(x) + noise * bump);
    }
    // Test points: the curve itself, on a fine grid.
    let grid = input["grid"].as_i64();
    let mut test_xs = Vec::new();
    let mut test_ys = Vec::new();
    for k in 0..grid {
        let x = -1.0 + 2.0 * k as f64 / (grid - 1) as f64;
        test_xs.push(x);
        test_ys.push(target(x));
    }

    t.legend("done", "The true curve");
    t.legend("target", "The fitted curve");
    let mut plane = t.plane("data", &input["plane"]);
    let low = plane.y_min();
    let high = plane.y_max();
    let truth: Vec<(f64, f64)> = test_xs.iter().zip(&test_ys).map(|(&x, &y)| (x, y)).collect();
    plane.path("truth", &truth, false, "done");
    for k in 0..xs.len() {
        plane.add(xs[k], clamp(ys[k], low, high));
    }
    let chart = t.plot("error", &["test", "train"], "features", "mean squared error");
    t.set("training points", count);

    let mut worst = 0;
    let mut worst_error = 0.0;
    let mut last_error = 0.0;
    for (index, &p) in sizes.iter().enumerate() {
        let features: Matrix = xs.iter().map(|&x| legendre(x, p as usize)).collect();
        let weights = fit(&features, &ys, ridge);
        let train_error = mean_squared_error(&weights, &xs, &ys);
        let test_error = mean_squared_error(&weights, &test_xs, &test_ys);
        t.set("features", p);
        // A fit that leaves the picture is drawn along its edge.
        let curve: Vec<(f64, f64)> = test_xs.iter().map(|&x| (x, clamp(predict(&weights, x), low, high))).collect();
        plane.path("fit", &curve, false, "target");
        chart.add("train", p, train_error);
        chart.add("test", p, test_error);
        if p == count {
            let lead = format!("{p} features for {count} points: ");
            if ridge > 1e-6 {
                t.note(format!(
                    "{lead}the fit could reach every point, but the ridge makes the weights that takes too costly"
                ));
            } else if noise == 0.0 {
                t.note(format!(
                    "{lead}one fit passes through them all, and with no noise in the points it lies on the curve"
                ));
            } else {
                t.note(format!("{lead}the fit must pass through every noisy point, and only one fit can"));
            }
        }
        if index == 0 || test_error > worst_error {
            worst = p;
            worst_error = test_error;
        }
        last_error = test_error;
    }

    t.set("worst test error at features", worst);
    t.set("worst test error x 1000", thousandths(worst_error));
    t.set("last test error x 1000", thousandths(last_error));
    if worst_error > 10.0 * last_error && count - 2 <= worst && worst <= count + 2 {
        t.note(format!(
            "Test error peaks at {worst} features, where the model can only just fit the {count} points, and falls again beyond"
        ));
    } else {
        t.note(format!("No peak stands out near {count} features in this sweep"));
    }
}
