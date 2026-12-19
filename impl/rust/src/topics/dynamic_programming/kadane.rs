//! Kadane's algorithm: the contiguous run of values with the largest sum, in one pass.

use algoviz::prelude::*;

/// a[lo..hi] sums to total: (lo, hi, total).
type Window = (usize, usize, i64);

/// Return the window with the largest sum of any non-empty run in a.
fn max_subarray(a: &TracedArray, t: &Tracer) -> Window {
    a.pointer("i", 0);
    let mut current = a.get(0); // the largest sum of a run that ends exactly at i
    let mut start = 0; // where that run begins
    a.pointer("start", start);
    t.set("current sum", current);
    let mut best = current;
    let mut lo = 0;
    let mut hi = 0;
    a.range("best window", lo, hi);
    t.set("best sum", best);

    for i in 1..a.size() {
        a.pointer("i", i);
        let x = a.get(i);
        if current < 0 {
            current = x; // a run that sums to less than nothing is not worth extending
            start = i;
            a.pointer("start", start);
        } else {
            current += x;
        }
        t.set("current sum", current);
        if current > best {
            best = current;
            lo = start;
            hi = i;
            a.range("best window", lo, hi);
            t.set("best sum", best);
        }
    }
    (lo, hi, best)
}

pub fn run(input: &Json, t: &Tracer) {
    let a = t.array("a", input["values"].as_i64_vec());
    max_subarray(&a, t);
}
