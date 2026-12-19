//! k-fold cross-validation: estimate how well a model will do on new data, using only the data you have.
//!
//! The points are dealt into k folds. Each fold in turn is held out: the model is fitted to the other k - 1 folds and
//! its error measured on the fold it never saw. The k errors are averaged. Here this chooses a polynomial's degree,
//! and the choice is then checked against points held back from the start. A second mode shows leakage: choosing
//! features with all the data before splitting it lets the held-out folds influence the model they are meant to test.

use algoviz::prelude::*;

const RIDGE: f64 = 1e-6; // added to the diagonal so a fit with fewer points than coefficients still has one answer
const CURVE: i64 = 41; // a fitted curve is drawn through this many points

type Matrix = Vec<Vec<f64>>;

/// Gaussian elimination with partial pivoting (the first of equal pivots wins).
fn solve(matrix: &Matrix, right: &[f64]) -> Vec<f64> {
    let n = right.len();
    let mut a: Matrix = Vec::new();
    for r in 0..n {
        let mut row = matrix[r].clone();
        row.push(right[r]);
        a.push(row);
    }
    for col in 0..n {
        let mut pivot = col;
        for r in col + 1..n {
            if a[r][col].abs() > a[pivot][col].abs() {
                pivot = r;
            }
        }
        a.swap(col, pivot);
        for r in col + 1..n {
            let factor = a[r][col] / a[col][col];
            for c in col..=n {
                a[r][c] -= factor * a[col][c];
            }
        }
    }
    let mut solution = vec![0.0; n];
    for r in (0..n).rev() {
        let mut total = a[r][n];
        for c in r + 1..n {
            total -= a[r][c] * solution[c];
        }
        solution[r] = total / a[r][r];
    }
    solution
}

/// The coefficients minimising the squared error, from the normal equations (XᵀX + ridge·I) w = Xᵀy.
fn least_squares(rows: &Matrix, targets: &[f64]) -> Vec<f64> {
    let size = rows[0].len();
    let mut matrix = vec![vec![0.0; size]; size];
    let mut right = vec![0.0; size];
    for k in 0..rows.len() {
        for i in 0..size {
            right[i] += rows[k][i] * targets[k];
            for j in 0..size {
                matrix[i][j] += rows[k][i] * rows[k][j];
            }
        }
    }
    for (i, row) in matrix.iter_mut().enumerate() {
        row[i] += RIDGE;
    }
    solve(&matrix, &right)
}

fn powers(x: f64, degree: i64) -> Vec<f64> {
    let mut row = vec![1.0];
    for _ in 0..degree {
        row.push(row[row.len() - 1] * x);
    }
    row
}

/// Horner's rule.
fn evaluate(coefficients: &[f64], x: f64) -> f64 {
    let mut total = 0.0;
    for &c in coefficients.iter().rev() {
        total = total * x + c;
    }
    total
}

fn square_error(coefficients: &[f64], xs: &[f64], ys: &[f64], members: &[usize]) -> f64 {
    let mut total = 0.0;
    for &k in members {
        let miss = evaluate(coefficients, xs[k]) - ys[k];
        total += miss * miss;
    }
    total / members.len() as f64
}

fn fit(xs: &[f64], ys: &[f64], members: &[usize], degree: i64) -> Vec<f64> {
    let rows: Matrix = members.iter().map(|&k| powers(xs[k], degree)).collect();
    let targets: Vec<f64> = members.iter().map(|&k| ys[k]).collect();
    least_squares(&rows, &targets)
}

/// Shuffle the points, then deal them round the folds like cards: fold[k] is point k's fold.
fn deal(prng: &mut Prng, count: usize, folds: usize) -> Vec<usize> {
    let mut order: Vec<usize> = (0..count).collect();
    prng.shuffle(&mut order);
    let mut fold = vec![0; count];
    for (position, &k) in order.iter().enumerate() {
        fold[k] = position % folds;
    }
    fold
}

/// The fitted polynomial across the plane, clipped to its height so a wild fit stays on the picture.
fn curve(coefficients: &[f64], plane: &TracedPlane) -> Vec<(f64, f64)> {
    let mut line = Vec::new();
    for s in 0..CURVE {
        let x = plane.x_min() + (plane.x_max() - plane.x_min()) * s as f64 / (CURVE - 1) as f64;
        let y = evaluate(coefficients, x);
        line.push((
            x,
            if y < plane.y_min() {
                plane.y_min()
            } else if y > plane.y_max() {
                plane.y_max()
            } else {
                y
            },
        ));
    }
    line
}

fn members_of(training: &[usize], fold: &[usize], f: usize, inside: bool) -> Vec<usize> {
    training.iter().copied().filter(|&k| (fold[k] == f) == inside).collect()
}

fn choose_degree(input: &Json, t: &Tracer) {
    let mut prng = Prng::new(input["seed"].as_u64());
    let count = input["points"].as_usize();
    let test_count = input["test"].as_usize();
    let noise = input["noise"].as_f64();
    let mut xs = Vec::new();
    let mut ys = Vec::new();
    for _ in 0..count + test_count {
        let x = prng.next_double() * 2.0 - 1.0;
        xs.push(x);
        let wobble = prng.next_gaussian();
        ys.push(fmath::sin(3.0 * x) + noise * wobble);
    }
    let training: Vec<usize> = (0..count).collect();
    let test: Vec<usize> = (count..count + test_count).collect();
    let folds = input["folds"].as_usize();
    let repeats = input["repeats"].as_usize();
    let degrees = input["degrees"].as_i64();
    let detailed = repeats == 1 && folds <= 5;
    t.legend("active", "Held-out fold");
    t.legend("done", "Chosen degree");
    t.legend("target", "Lowest test error");

    let mut plane = t.plane("data", &input["plane"]);
    let mut dots = Vec::new();
    for &k in &training {
        dots.push(plane.add(xs[k], ys[k]));
    }
    for &k in &test {
        let point = plane.add_with(xs[k], ys[k], None, "diamond");
        plane.mark(point, "visited");
    }
    let shuffles: Vec<Vec<usize>> = (0..repeats).map(|_| deal(&mut prng, count, folds)).collect();
    for &k in &training {
        plane.group(dots[k], shuffles[0][k]);
    }
    let rows: Vec<String> = (0..=degrees).map(|d| format!("degree {d}")).collect();
    let mut table = t.table("errors", &rows, &["training", "validation", "test"]);
    let mut names = vec!["training".to_string(), "test".to_string()];
    for r in 0..repeats {
        names.push(if repeats > 1 { format!("validation {}", r + 1) } else { "validation".to_string() });
    }
    let chart = t.plot_with(
        "mean squared error",
        &names,
        "degree",
        "mean squared error",
        &PlotOptions { log_y: true, ..Default::default() },
    );
    t.set("folds", folds);

    let mut validation = Vec::new();
    let mut test_errors = Vec::new();
    for degree in 0..=degrees {
        let everything = fit(&xs, &ys, &training, degree);
        plane.path("fit on all points", &curve(&everything, &plane), false, "path");
        let mut total = 0.0;
        for (r, shuffle) in shuffles.iter().enumerate() {
            let mut fold_total = 0.0;
            for f in 0..folds {
                let held = members_of(&training, shuffle, f, true);
                let kept = members_of(&training, shuffle, f, false);
                let coefficients = fit(&xs, &ys, &kept, degree);
                let error = square_error(&coefficients, &xs, &ys, &held);
                fold_total += error;
                if detailed {
                    let held_dots: Vec<usize> = held.iter().map(|&k| dots[k]).collect();
                    plane.mark_all(&held_dots, "active");
                    plane.path("fit without the fold", &curve(&coefficients, &plane), false, "frontier");
                    t.set("fold error", error);
                    plane.mark_all(&held_dots, "idle");
                }
            }
            chart.add(&names[2 + r], degree, fold_total / folds as f64);
            total += fold_total / folds as f64;
        }
        validation.push(total / repeats as f64);
        test_errors.push(square_error(&everything, &xs, &ys, &test));
        let training_error = square_error(&everything, &xs, &ys, &training);
        let d = degree as usize;
        table.set_real(degree, 0, training_error);
        table.set_real(degree, 1, validation[d]);
        table.set_real(degree, 2, test_errors[d]);
        chart.add("training", degree, training_error);
        chart.add("test", degree, test_errors[d]);
    }

    let mut chosen = 0;
    let mut best = 0;
    for d in 1..=degrees as usize {
        if validation[d] < validation[chosen] {
            chosen = d;
        }
        if test_errors[d] < test_errors[best] {
            best = d;
        }
    }
    table.mark(chosen, 1, "done");
    table.mark(best, 2, "target");
    plane.path("fit on all points", &curve(&fit(&xs, &ys, &training, chosen as i64), &plane), false, "path");
    t.set("chosen degree", chosen);
    let held_back = test.len();
    if chosen == best {
        t.note(format!(
            "Cross-validation picks degree {chosen}, which is also the degree with the lowest error on the {held_back} held-back points"
        ));
    } else {
        t.note(format!(
            "Cross-validation picks degree {chosen}; on the {held_back} held-back points degree {best} would have done best"
        ));
    }
    if folds == count {
        t.note(
            "Leave-one-out: every model is fitted to all points but one, so the estimate is nearly free of the \
             pessimism of smaller training sets, and no shuffle can change it",
        );
    } else if repeats > 1 {
        t.note(format!(
            "With {folds} folds each model sees only {} of the {count} points, and each shuffle of the same points gives a different validation curve",
            count - count / folds
        ));
    }
}

/// Newton's method for the square root: the same steps in every language.
fn square_root(x: f64) -> f64 {
    if x <= 0.0 {
        return 0.0;
    }
    let mut guess = if x > 1.0 { x } else { 1.0 };
    for _ in 0..80 {
        let better = 0.5 * (guess + x / guess);
        if better >= guess {
            break;
        }
        guess = better;
    }
    guess
}

/// Pearson's correlation over the listed rows.
fn correlation(xs: &[f64], ys: &[f64], members: &[usize]) -> f64 {
    let mut mean_x = 0.0;
    let mut mean_y = 0.0;
    for &k in members {
        mean_x += xs[k];
        mean_y += ys[k];
    }
    mean_x /= members.len() as f64;
    mean_y /= members.len() as f64;
    let mut cross = 0.0;
    let mut square_x = 0.0;
    let mut square_y = 0.0;
    for &k in members {
        let dx = xs[k] - mean_x;
        let dy = ys[k] - mean_y;
        cross += dx * dy;
        square_x += dx * dx;
        square_y += dy * dy;
    }
    let spread = square_root(square_x * square_y);
    if spread > 0.0 { cross / spread } else { 0.0 }
}

/// The `count` features most correlated with the target over these rows (by size; the first on a tie). Each
/// feature's correlation is written into the table and the chosen ones are marked.
fn strongest(
    columns: &[Vec<f64>],
    ys: &[f64],
    members: &[usize],
    count: usize,
    table: &mut TracedGrid,
    column: usize,
) -> Vec<usize> {
    let mut scores = Vec::new();
    for (j, values) in columns.iter().enumerate() {
        let r = correlation(values, ys, members);
        table.set_real(j, column, r);
        scores.push(r * r);
    }
    let mut chosen: Vec<usize> = Vec::new();
    for _ in 0..count {
        let mut best: Option<usize> = None;
        for j in 0..columns.len() {
            let taken = chosen.contains(&j);
            if !taken && best.is_none_or(|b| scores[j] > scores[b]) {
                best = Some(j);
            }
        }
        let best = best.unwrap();
        chosen.push(best);
        table.mark(best, column, "target");
    }
    chosen.sort();
    chosen
}

/// Fit y = w0 + Σ w_j·feature_j on fit_rows by least squares; the mean squared error on test_rows.
fn regression_error(
    columns: &[Vec<f64>],
    ys: &[f64],
    chosen: &[usize],
    fit_rows: &[usize],
    test_rows: &[usize],
) -> f64 {
    let mut rows = Vec::new();
    let mut targets = Vec::new();
    for &k in fit_rows {
        let mut row = vec![1.0];
        for &j in chosen {
            row.push(columns[j][k]);
        }
        rows.push(row);
        targets.push(ys[k]);
    }
    let weights = least_squares(&rows, &targets);
    let mut total = 0.0;
    for &k in test_rows {
        let mut guess = weights[0];
        for (c, &j) in chosen.iter().enumerate() {
            guess += weights[c + 1] * columns[j][k];
        }
        let miss = guess - ys[k];
        total += miss * miss;
    }
    total / test_rows.len() as f64
}

/// Pure noise: no feature has anything to do with the target. Any skill an estimate reports is imagined.
fn leak(input: &Json, t: &Tracer) {
    let mut prng = Prng::new(input["seed"].as_u64());
    let count = input["points"].as_usize();
    let total = count + input["test"].as_usize();
    let width = input["features"].as_usize();
    let mut columns = Vec::new();
    for _ in 0..width {
        let column: Vec<f64> = (0..total).map(|_| prng.next_gaussian()).collect();
        columns.push(column);
    }
    let ys: Vec<f64> = (0..total).map(|_| prng.next_gaussian()).collect();
    let training: Vec<usize> = (0..count).collect();
    let test: Vec<usize> = (count..total).collect();
    let folds = input["folds"].as_usize();
    let select = input["select"].as_usize();
    let fold = deal(&mut prng, count, folds);
    t.legend("target", "Selected feature");
    t.legend("rejected", "Optimistic estimate");

    let features: Vec<String> = (0..width).map(|j| format!("x{}", j + 1)).collect();
    let mut subsets = vec!["all points".to_string()];
    for f in 0..folds {
        subsets.push(format!("without fold {}", f + 1));
    }
    let mut table = t.table("correlation with y", &features, &subsets);
    let mut estimates =
        t.table("estimates", &["leaky CV", "honest CV", "new points", "guess the mean"], &["mean squared error"]);
    let chart = t.plot("error per fold", &["leaky", "honest"], "fold", "mean squared error");
    t.note(format!(
        "{width} features of pure noise and a target of pure noise: no model can beat guessing the mean on new points"
    ));

    // Leaky: choose the features with every point, then cross-validate only the fitting.
    let leaked = strongest(&columns, &ys, &training, select, &mut table, 0);
    t.note(format!("Choose the {select} features most correlated with y over all {count} points, before any split"));
    let mut leaky_total = 0.0;
    let mut honest_total = 0.0;
    for f in 0..folds {
        let held = members_of(&training, &fold, f, true);
        let kept = members_of(&training, &fold, f, false);
        let leaky = regression_error(&columns, &ys, &leaked, &kept, &held);
        chart.add("leaky", f + 1, leaky);
        leaky_total += leaky;
        // Honest: the choice of features is part of the model, so it is made again without the held-out fold.
        let own = strongest(&columns, &ys, &kept, select, &mut table, f + 1);
        let honest = regression_error(&columns, &ys, &own, &kept, &held);
        chart.add("honest", f + 1, honest);
        honest_total += honest;
    }
    estimates.set_real(0, 0, leaky_total / folds as f64);
    estimates.set_real(1, 0, honest_total / folds as f64);
    estimates.set_real(2, 0, regression_error(&columns, &ys, &leaked, &training, &test));
    let mut mean = 0.0;
    for &k in &training {
        mean += ys[k];
    }
    mean /= count as f64;
    let mut guess = 0.0;
    for &k in &test {
        guess += (ys[k] - mean) * (ys[k] - mean);
    }
    estimates.set_real(3, 0, guess / test.len() as f64);
    if leaky_total < honest_total {
        estimates.mark(0, 0, "rejected");
        t.note(
            "The leaky estimate is lower than the honest one: the held-out folds helped choose the features, so they \
             were never really held out",
        );
    } else {
        t.note(
            "Here the leaky estimate happens not to be lower: the leak is a bias on average, not a guarantee in every \
             draw",
        );
    }
}

pub fn run(input: &Json, t: &Tracer) {
    if input["mode"].as_str() == "selection" {
        leak(input, t);
    } else {
        choose_degree(input, t);
    }
}
