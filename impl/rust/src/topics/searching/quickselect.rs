//! Quickselect: the value that sorting would put at index k, without sorting everything.

use algoviz::prelude::*;

/// Move everything smaller than the pivot to its left; return the pivot's index.
fn partition(a: &mut TracedArray, lo: i64, hi: i64) -> i64 {
    a.mark(hi, "pivot");
    let mut i = lo;
    for j in lo..hi {
        if a.less(j, hi) {
            a.swap(i, j);
            i += 1;
        }
    }
    a.swap(i, hi);
    a.mark(i, "done");
    i
}

/// Return the k-th smallest value, counting from k = 0 for the minimum.
/// Rearranges a so that the answer is at index k. Requires 0 <= k < a.size().
fn quickselect(a: &mut TracedArray, t: &Tracer, k: i64) -> i64 {
    t.set("k", k);
    a.pointer("k", k);
    let mut lo = 0;
    let mut hi = a.size() as i64 - 1;
    while lo < hi {
        a.range("search", lo, hi);
        let p = partition(a, lo, hi);
        if p == k {
            break;
        }
        if k < p {
            hi = p - 1;
        } else {
            lo = p + 1;
        }
    }
    a.range("search", k, k);
    let answer = a.get(k);
    a.mark(k, "path");
    answer
}

pub fn run(input: &Json, t: &Tracer) {
    let mut a = t.array("a", input["values"].as_i64_vec());
    quickselect(&mut a, t, input["k"].as_i64());
}
