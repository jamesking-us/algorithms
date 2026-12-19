//! Ternary search: find the peak of values that rise and then fall.

use algoviz::prelude::*;

/// Return the index of the maximum of a unimodal array.
/// The values must strictly increase up to the maximum and strictly decrease after it
/// (either side may be empty). Requires a.size() >= 1.
fn ternary_search(a: &TracedArray) -> i64 {
    let mut lo = 0;
    let mut hi = a.size() as i64 - 1;
    a.range("search", lo, hi);
    while lo < hi {
        let third = (hi - lo) / 3;
        let m1 = lo + third;
        let m2 = hi - third;
        a.pointer("m1", m1);
        a.pointer("m2", m2);
        if a.less(m1, m2) {
            lo = m1 + 1; // still rising at m1: the peak is to its right
        } else {
            hi = m2 - 1; // already falling at m2: the peak is to its left
        }
        a.range("search", lo, hi);
    }
    a.pointer("m1", -1);
    a.pointer("m2", -1);
    a.mark(lo, "path");
    lo
}

pub fn run(input: &Json, t: &Tracer) {
    let a = t.array("a", input["values"].as_i64_vec());
    ternary_search(&a);
}
