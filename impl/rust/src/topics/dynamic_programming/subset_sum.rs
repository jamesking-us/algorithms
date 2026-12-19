//! Subset sum: can some of the numbers be chosen so that they add up to the target?

use algoviz::prelude::*;

/// Return the indices of values that add up to target, or nothing if no subset does.
fn subset_sum(values: &[i64], target: i64, t: &Tracer) -> Option<Vec<usize>> {
    let n = values.len();
    let mut row_labels = vec!["none".to_string()];
    for v in values {
        row_labels.push(v.to_string());
    }
    let mut col_labels = Vec::new();
    for s in 0..=target {
        col_labels.push(s.to_string());
    }
    let mut dp = t.table("dp", &row_labels, &col_labels);
    dp.set(0, 0, 1); // choosing nothing adds up to 0
    for s in 1..=target {
        dp.set(0, s, 0);
    }

    for i in 1..=n {
        let value = values[i - 1];
        for s in 0..=target {
            let mut reachable = dp.get(i - 1, s); // without this number
            if reachable == 0 && value <= s {
                reachable = dp.get(i - 1, s - value); // with this number
            }
            dp.set(i, s, reachable);
        }
    }

    if dp.value(n, target) == 0 {
        t.note("No subset adds up to the target");
        return None;
    }

    // Walk back from the corner: a number is needed only where the cell above holds 0.
    let mut chosen = Vec::new();
    let mut s = target;
    for i in (1..=n).rev() {
        if dp.value(i - 1, s) == 1 {
            dp.mark(i, s, "visited");
        } else {
            dp.mark(i, s, "path");
            chosen.push(i - 1);
            s -= values[i - 1];
        }
    }
    chosen.reverse();
    Some(chosen)
}

pub fn run(input: &Json, t: &Tracer) {
    subset_sum(&input["values"].as_i64_vec(), input["target"].as_i64(), t);
}
