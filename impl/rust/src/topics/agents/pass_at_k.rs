//! pass@k and pass^k: run every task of an eval several times and ask two questions of the first k
//! attempts. pass@k is the share of tasks where at least one of them passed; pass^k is the share where
//! all of them passed. As k grows the first can only climb and the second can only fall.

use algoviz::prelude::*;

/// A stand-in for running an agent: attempt j at task i passes with probability rates[i] percent.
/// Fill the grid, one row per task, and return the outcomes.
fn noisy_attempts(rates: &[i64], attempts: usize, prng: &mut Prng, grid: &mut TracedGrid) -> Vec<Vec<bool>> {
    let mut outcomes = Vec::new();
    for (task, &rate) in rates.iter().enumerate() {
        let mut row = Vec::new();
        for attempt in 0..attempts {
            let passed = prng.next_int(100i64) < rate;
            grid.set(task, attempt, if passed { 1 } else { 0 });
            grid.mark(task, attempt, if passed { "done" } else { "rejected" });
            row.push(passed);
        }
        outcomes.push(row);
    }
    outcomes
}

/// For k = 1 .. the number of attempts, count the tasks with at least one pass among their first k
/// attempts, and the tasks whose first k attempts all passed. Return the two lists of counts.
fn pass_curves(grid: &TracedGrid, t: &Tracer) -> (Vec<i64>, Vec<i64>) {
    let tasks = grid.rows();
    let attempts = grid.cols();
    let columns: Vec<String> = (1..=attempts).map(|k| format!("k={k}")).collect();
    let mut by_k = t.table("tasks counted", &["pass@k", "pass^k"], &columns);
    let chart = t.plot("share of tasks", &["pass@k", "pass^k"], "k", "share of tasks");
    let mut any_passed = vec![false; tasks]; // so far, over attempts 1..k
    let mut all_passed = vec![true; tasks];
    let mut at_least_one = Vec::new();
    let mut every_time = Vec::new();
    for k in 1..=attempts {
        t.set("k", k);
        let mut some = 0;
        let mut every = 0;
        for task in 0..tasks {
            let passed = grid.get(task, k - 1) == 1;
            any_passed[task] = any_passed[task] || passed;
            all_passed[task] = all_passed[task] && passed;
            if any_passed[task] {
                some += 1;
            }
            if all_passed[task] {
                every += 1;
            }
        }
        by_k.set(0, k - 1, some);
        by_k.set(1, k - 1, every);
        chart.add("pass@k", k, some as f64 / tasks as f64);
        chart.add("pass^k", k, every as f64 / tasks as f64);
        at_least_one.push(some);
        every_time.push(every);
    }
    (at_least_one, every_time)
}

pub fn run(input: &Json, t: &Tracer) {
    t.legend("done", "Pass");
    t.legend("rejected", "Fail");
    let rates = input["rates"].as_i64_vec();
    let attempts = input["attempts"].as_usize();
    let tasks = rates.len();
    let rows: Vec<String> = (0..tasks).map(|i| format!("task {}", i + 1)).collect();
    let columns: Vec<String> = (0..attempts).map(|j| (j + 1).to_string()).collect();
    let mut grid = t.table("attempts", &rows, &columns);
    let mut prng = Prng::new(input["seed"].as_u64());
    noisy_attempts(&rates, attempts, &mut prng, &mut grid);
    let (at_least_one, every_time) = pass_curves(&grid, t);
    t.note(format!(
        "With one attempt {} of {tasks} tasks pass. With {attempts} attempts, {} pass at least once (pass@{attempts}) \
         and {} pass every time (pass^{attempts})",
        at_least_one[0],
        at_least_one[at_least_one.len() - 1],
        every_time[every_time.len() - 1]
    ));
}
