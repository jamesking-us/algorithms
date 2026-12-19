//! Item response theory, one-parameter (Rasch) model: every system has an ability and every task a
//! difficulty, on one scale, and the chance that a system passes a task is sigmoid(ability - difficulty).
//! Fit both sets of numbers to a pass/fail matrix by gradient ascent on the log likelihood, then sort the
//! matrix by them. A system is judged by which tasks it passed, not only by how many, so systems that ran
//! different tasks can be compared. The matrix is invented; the fit is real.

use algoviz::prelude::*;

const NOT_RUN: i64 = -1; // a cell of the matrix for a task the system was not given
const RATE: f64 = 0.2;
const EPOCHS: i64 = 400;
const LIMIT: f64 = 5.0; // abilities and difficulties are kept within -LIMIT..LIMIT
const SHOWN: [i64; 9] = [1, 2, 5, 10, 20, 50, 100, 200, 400]; // epochs after which the table is brought up to date
const SURPRISE: f64 = 0.8; // a result is surprising when the model gave it less than 1 - SURPRISE

type Matrix = Vec<Vec<i64>>;

/// The number to two decimal places, written the same way in every language.
fn decimal(value: f64) -> String {
    let hundredths = ((if value < 0.0 { -value } else { value }) * 100.0 + 0.5) as i64;
    let text = format!("{}.{}{}", hundredths / 100, hundredths % 100 / 10, hundredths % 10);
    if value < 0.0 && hundredths > 0 { format!("-{text}") } else { text }
}

fn clamp(value: f64) -> f64 {
    if value > LIMIT {
        return LIMIT;
    }
    if value < -LIMIT {
        return -LIMIT;
    }
    value
}

/// The log of the probability the model gives to the whole matrix: the sum, over every result, of the
/// log of the probability it gave to what happened.
fn log_likelihood(results: &Matrix, ability: &[f64], difficulty: &[f64]) -> f64 {
    let mut total = 0.0;
    for s in 0..ability.len() {
        for k in 0..difficulty.len() {
            if results[s][k] == NOT_RUN {
                continue;
            }
            let z = ability[s] - difficulty[k];
            let margin = if results[s][k] == 1 { z } else { -z };
            total -= fmath::log(1.0 + fmath::exp(-margin));
        }
    }
    total
}

/// One step of gradient ascent. The slope of the log likelihood in an ability is the system's passes
/// minus the passes the model expected of it; in a difficulty it is the same for the task with the sign
/// turned round.
fn step(results: &Matrix, ability: &mut [f64], difficulty: &mut [f64]) {
    let mut slope_ability = vec![0.0; ability.len()];
    let mut slope_difficulty = vec![0.0; difficulty.len()];
    for s in 0..ability.len() {
        for k in 0..difficulty.len() {
            if results[s][k] == NOT_RUN {
                continue;
            }
            let error = results[s][k] as f64 - fmath::sigmoid(ability[s] - difficulty[k]);
            slope_ability[s] += error;
            slope_difficulty[k] -= error;
        }
    }
    for s in 0..ability.len() {
        ability[s] = clamp(ability[s] + RATE * slope_ability[s]);
    }
    for k in 0..difficulty.len() {
        difficulty[k] = clamp(difficulty[k] + RATE * slope_difficulty[k]);
    }
}

/// The value to two decimal places, for a cell.
fn rounded(value: f64) -> f64 {
    let hundredths = ((if value < 0.0 { -value } else { value }) * 100.0 + 0.5) as i64;
    if value < 0.0 { (-hundredths) as f64 / 100.0 } else { hundredths as f64 / 100.0 }
}

struct Fitted {
    ability: Vec<f64>,
    difficulty: Vec<f64>,
}

/// Fit abilities and difficulties, both starting at zero.
fn fit(results: &Matrix, table: &mut TracedGrid, chart: &TracedPlot, t: &Tracer) -> Fitted {
    let systems = results.len();
    let tasks = results[0].len();
    let mut f = Fitted { ability: vec![0.0; systems], difficulty: vec![0.0; tasks] };
    chart.add("log likelihood", 0, log_likelihood(results, &f.ability, &f.difficulty));
    let mut shown = 0;
    for epoch in 1..=EPOCHS {
        step(results, &mut f.ability, &mut f.difficulty);
        if epoch <= 10 || epoch % 20 == 0 {
            chart.add("log likelihood", epoch, log_likelihood(results, &f.ability, &f.difficulty));
        }
        if shown < SHOWN.len() && epoch == SHOWN[shown] {
            shown += 1;
            t.set("epoch", epoch);
            for s in 0..systems {
                table.set_real(s, tasks + 1, rounded(f.ability[s]));
            }
            for k in 0..tasks {
                table.set_real(systems, k, rounded(f.difficulty[k]));
            }
        }
    }
    f
}

/// How badly task k fits: the squared surprises of its results, divided by what the model expects them
/// to add up to. About 1 is what the model predicts; well above it means the task's results go against
/// the order the other tasks agree on.
fn misfit(results: &Matrix, ability: &[f64], difficulty: &[f64], k: usize) -> f64 {
    let mut surprise = 0.0;
    let mut expected = 0.0;
    for s in 0..ability.len() {
        if results[s][k] == NOT_RUN {
            continue;
        }
        let p = fmath::sigmoid(ability[s] - difficulty[k]);
        let x = results[s][k] as f64;
        surprise += (x - p) * (x - p);
        expected += p * (1.0 - p);
    }
    if expected > 0.0 { surprise / expected } else { 0.0 }
}

/// Positions in order of value, largest first; of two equal ones the earlier position first.
fn descending(values: &[f64]) -> Vec<usize> {
    let mut order: Vec<usize> = Vec::new();
    for i in 0..values.len() {
        let mut place = order.len();
        while place > 0 && values[order[place - 1]] < values[i] {
            place -= 1;
        }
        order.insert(place, i);
    }
    order
}

/// '1' is a pass, '0' a fail and '.' a task the system was not given.
fn read_matrix(rows: &Json) -> Matrix {
    let mut results = Matrix::new();
    for row in rows.as_array() {
        let line: Vec<i64> = row
            .as_str()
            .chars()
            .map(|ch| {
                if ch == '1' {
                    1
                } else if ch == '0' {
                    0
                } else {
                    NOT_RUN
                }
            })
            .collect();
        results.push(line);
    }
    results
}

/// The matrix as table rows in the given order, with a spare column for the abilities and a spare row
/// for the difficulties.
fn cells(results: &Matrix, system_order: &[usize], task_order: &[usize]) -> Vec<Json> {
    let mut rows: Vec<Json> = Vec::new();
    for &s in system_order {
        let mut row: Vec<Json> = Vec::new();
        for &k in task_order {
            let x = results[s][k];
            row.push(if x == NOT_RUN { Json::Null } else { Json::from(x) });
        }
        row.push(Json::Null);
        row.push(Json::Null);
        rows.push(Json::Array(row));
    }
    rows.push(Json::Array(vec![Json::Null; task_order.len() + 2]));
    rows
}

fn in_order(count: usize) -> Vec<usize> {
    (0..count).collect()
}

pub fn run(input: &Json, t: &Tracer) {
    t.legend("done", "Pass");
    t.legend("target", "Surprising result");
    t.legend("frontier", "Stopped at the limit");
    t.legend("pivot", "Fits badly");
    let names = input["systems"].as_string_vec();
    let results = read_matrix(&input["matrix"]);
    let systems = results.len();
    let tasks = results[0].len();
    let task_names: Vec<String> = (0..tasks).map(|k| format!("t{}", k + 1)).collect();
    let mut row_labels = names.clone();
    row_labels.push("difficulty".to_string());
    let mut col_labels = task_names.clone();
    col_labels.push("passed".to_string());
    col_labels.push("ability".to_string());
    let mut table = t.grid(
        "results",
        &Json::object(vec![
            ("values", Json::Array(cells(&results, &in_order(systems), &in_order(tasks)))),
            ("row_labels", Json::from(&row_labels)),
            ("col_labels", Json::from(&col_labels)),
        ]),
    );
    let mut passed = vec![0i64; systems];
    let mut given = vec![0i64; systems];
    for s in 0..systems {
        for &x in &results[s] {
            if x != NOT_RUN {
                given[s] += 1;
                passed[s] += x;
            }
        }
        table.set_text(s, tasks, &format!("{}/{}", passed[s], given[s]));
    }
    let chart = t.plot("log likelihood", &["log likelihood"], "epoch", "log likelihood");
    let f = fit(&results, &mut table, &chart, t);
    let ability = &f.ability;
    let difficulty = &f.difficulty;

    // The same matrix, strongest system at the top and easiest task on the left.
    let system_order = descending(ability);
    let ease: Vec<f64> = difficulty.iter().map(|&d| -d).collect();
    let task_order = descending(&ease);
    let mut values = cells(&results, &system_order, &task_order);
    values.push(Json::Array(vec![Json::Null; tasks + 2]));
    let mut sorted_rows: Vec<String> = system_order.iter().map(|&s| names[s].clone()).collect();
    sorted_rows.push("difficulty".to_string());
    sorted_rows.push("misfit".to_string());
    let mut sorted_cols: Vec<String> = task_order.iter().map(|&k| task_names[k].clone()).collect();
    sorted_cols.push("passed".to_string());
    sorted_cols.push("ability".to_string());
    let mut ordered = t.grid(
        "sorted",
        &Json::object(vec![
            ("values", Json::Array(values)),
            ("row_labels", Json::from(&sorted_rows)),
            ("col_labels", Json::from(&sorted_cols)),
        ]),
    );
    let mut stopped: Vec<String> = Vec::new();
    for r in 0..systems {
        let s = system_order[r];
        ordered.set_text(r, tasks, &format!("{}/{}", passed[s], given[s]));
        ordered.set_real(r, tasks + 1, rounded(ability[s]));
        if ability[s] >= LIMIT || ability[s] <= -LIMIT {
            ordered.mark(r, tasks + 1, "frontier");
            stopped.push(names[s].clone());
        }
        for c in 0..tasks {
            let k = task_order[c];
            if results[s][k] == NOT_RUN {
                continue;
            }
            let p = fmath::sigmoid(ability[s] - difficulty[k]);
            if (results[s][k] == 1 && p < 1.0 - SURPRISE) || (results[s][k] == 0 && p > SURPRISE) {
                ordered.mark(r, c, "target");
            } else if results[s][k] == 1 {
                ordered.mark(r, c, "done");
            }
        }
    }
    let mut worst: Option<usize> = None; // the column of the task that fits worst
    let mut worst_fit = 0.0;
    for c in 0..tasks {
        let k = task_order[c];
        ordered.set_real(systems, c, rounded(difficulty[k]));
        if difficulty[k] >= LIMIT || difficulty[k] <= -LIMIT {
            ordered.mark(systems, c, "frontier");
            stopped.push(task_names[k].clone());
        }
        let fit_k = misfit(&results, ability, difficulty, k);
        ordered.set_real(systems + 1, c, rounded(fit_k));
        if fit_k > worst_fit {
            worst = Some(c);
            worst_fit = fit_k;
        }
    }
    t.set("log likelihood", rounded(log_likelihood(&results, ability, difficulty)));
    if !stopped.is_empty() {
        let listed = stopped.join(", ");
        t.note(format!(
            "No finite value fits {listed}: every result there is the same, so the likelihood keeps rising as the \
             estimate runs off, and the fit stops it at the limit of {}",
            decimal(LIMIT)
        ));
    }
    if worst_fit > 2.0
        && let Some(worst) = worst
    {
        ordered.mark(systems + 1, worst, "pivot");
        t.note(format!(
            "{} fits badly (misfit {}): its passes and fails run against the order the other tasks agree on, which \
             is what a wrong answer key or a broken grader looks like",
            task_names[task_order[worst]],
            decimal(worst_fit)
        ));
    }
    // Two systems with the same raw score that the model ranks furthest apart.
    let mut pair: Option<(usize, usize)> = None;
    let mut gap = 0.5;
    for a in 0..systems {
        for b in 0..systems {
            if passed[a] == passed[b] && given[a] == given[b] && ability[a] - ability[b] > gap {
                pair = Some((a, b));
                gap = ability[a] - ability[b];
            }
        }
    }
    if let Some((a, b)) = pair {
        t.note(format!(
            "{} and {} both passed {} of {} tasks, but {} was given harder ones: ability {} against {}",
            names[a],
            names[b],
            passed[a],
            given[a],
            names[a],
            decimal(ability[a]),
            decimal(ability[b])
        ));
    }
}
