//! Sliding window: the largest sum of k consecutive values, in one pass.

use algoviz::prelude::*;

/// Return the largest sum of any k consecutive values. Requires 1 <= k <= a.size().
fn max_window_sum(a: &TracedArray, t: &Tracer, k: i64) -> i64 {
    t.set("k", k);
    a.range("window", 0, k - 1);
    let mut total = 0;
    for i in 0..k {
        total += a.get(i);
    }
    t.set("sum", total);
    let mut best = total;
    let mut best_start = 0;
    t.set("best", best);
    a.pointer("best", best_start);

    for right in k..a.size() as i64 {
        let left = right - k + 1;
        total += a.get(right); // this value enters the window
        total -= a.get(left - 1); // this value leaves it
        a.range("window", left, right);
        t.set("sum", total);
        if total > best {
            best = total;
            best_start = left;
            t.set("best", best);
            a.pointer("best", best_start);
        }
    }

    a.range("window", best_start, best_start + k - 1);
    for i in best_start..best_start + k {
        a.mark(i, "path");
    }
    best
}

pub fn run(input: &Json, t: &Tracer) {
    let a = t.array("a", input["values"].as_i64_vec());
    max_window_sum(&a, t, input["k"].as_i64());
}
