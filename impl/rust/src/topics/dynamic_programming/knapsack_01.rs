//! 0/1 knapsack: the most valuable set of items that fits, where each item is taken or left.

use algoviz::prelude::*;

/// Return the indices of a most valuable set of items whose total weight fits in capacity.
fn knapsack(weights: &[i64], values: &[i64], capacity: i64, t: &Tracer) -> Vec<usize> {
    let n = weights.len();
    let mut row_labels = vec!["none".to_string()];
    for k in 0..n {
        row_labels.push(format!("w{} v{}", weights[k], values[k]));
    }
    let mut col_labels = Vec::new();
    for c in 0..=capacity {
        col_labels.push(c.to_string());
    }
    let mut dp = t.table("dp", &row_labels, &col_labels);
    for c in 0..=capacity {
        dp.set(0, c, 0); // with no items to choose from, the knapsack is worth nothing
    }

    for i in 1..=n {
        let weight = weights[i - 1];
        let value = values[i - 1];
        for c in 0..=capacity {
            let skip = dp.get(i - 1, c);
            if weight > c {
                dp.set(i, c, skip); // the item does not fit
            } else {
                let rest = dp.get(i - 1, c - weight);
                dp.set(i, c, skip.max(rest + value));
            }
        }
    }
    t.set("best value", dp.value(n, capacity));

    // Walk back from the corner: a value that differs from the one above means the item was taken.
    let mut taken = Vec::new();
    let mut c = capacity;
    for i in (1..=n).rev() {
        if dp.value(i, c) != dp.value(i - 1, c) {
            dp.mark(i, c, "path");
            taken.push(i - 1);
            c -= weights[i - 1];
        } else {
            dp.mark(i, c, "visited");
        }
    }
    taken.reverse();
    taken
}

pub fn run(input: &Json, t: &Tracer) {
    knapsack(
        &input["weights"].as_i64_vec(),
        &input["values"].as_i64_vec(),
        input["capacity"].as_i64(),
        t,
    );
}
