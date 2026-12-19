//! Maximum subarray by divide and conquer: the best run lies in the left half, the right half, or across the middle.

use algoviz::prelude::*;

/// A run a[start..end] and its sum.
#[derive(Clone, Copy)]
struct Run {
    start: i64,
    end: i64,
    sum: i64,
}

/// The best run that contains both a[mid] and a[mid + 1]: the best end leftwards plus the best end rightwards.
fn best_crossing(a: &TracedArray, lo: i64, mid: i64, hi: i64) -> Run {
    a.pointer("mid", mid);
    let mut total = 0;
    let mut left_sum = 0;
    let mut start = mid;
    for i in (lo..=mid).rev() {
        total += a.get(i);
        if i == mid || total > left_sum {
            // the run must hold a[mid], so its first sum always counts
            left_sum = total;
            start = i;
            a.range("crossing", start, mid);
        }
    }
    total = 0;
    let mut right_sum = 0;
    let mut end = mid + 1;
    for j in mid + 1..=hi {
        total += a.get(j);
        if j == mid + 1 || total > right_sum {
            right_sum = total;
            end = j;
            a.range("crossing", start, end);
        }
    }
    a.pointer("mid", -1);
    Run { start, end, sum: left_sum + right_sum }
}

/// The run with the largest sum inside a[lo..hi].
fn best_in(a: &TracedArray, t: &Tracer, lo: i64, hi: i64) -> Run {
    t.enter("best", &[("lo", lo.into()), ("hi", hi.into())]);
    a.range("subarray", lo, hi);
    if lo == hi {
        let answer = Run { start: lo, end: lo, sum: a.get(lo) }; // one value: the only run there is
        t.exit();
        return answer;
    }
    let mid = (lo + hi) / 2;
    let left = best_in(a, t, lo, mid);
    let right = best_in(a, t, mid + 1, hi);
    a.range("subarray", lo, hi);
    let crossing = best_crossing(a, lo, mid, hi);
    t.set("left best", left.sum);
    t.set("crossing best", crossing.sum);
    t.set("right best", right.sum);
    let mut answer = left; // on a tie, left beats crossing and crossing beats right
    if crossing.sum > answer.sum {
        answer = crossing;
    }
    if right.sum > answer.sum {
        answer = right;
    }
    a.range("crossing", 0, -1);
    t.exit();
    answer
}

/// Return the run of a with the largest sum of any non-empty run.
fn max_subarray(a: &TracedArray, t: &Tracer) -> Run {
    let best = best_in(a, t, 0, a.size() as i64 - 1);
    a.range("subarray", 0, -1);
    a.range("crossing", 0, -1);
    a.range("best", best.start, best.end);
    for i in best.start..=best.end {
        a.mark(i, "path");
    }
    t.set("best sum", best.sum);
    best
}

pub fn run(input: &Json, t: &Tracer) {
    let a = t.array("values", input["values"].as_i64_vec());
    max_subarray(&a, t);
}
