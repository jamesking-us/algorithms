//! Binary search: halve a sorted range until the target is found or nothing is left.

use algoviz::prelude::*;

/// Return an index of target in the sorted array a, or None if it is absent.
fn binary_search(a: &TracedArray, t: &Tracer, target: i64) -> Option<i64> {
    t.set("target", target);
    let mut lo: i64 = 0;
    let mut hi = a.size() as i64 - 1;
    a.range("search", lo, hi);
    a.pointer("lo", lo);
    a.pointer("hi", hi);
    while lo <= hi {
        let mid = lo + (hi - lo) / 2;
        a.pointer("mid", mid);
        let value = a.get(mid);
        if value == target {
            a.mark(mid, "path");
            return Some(mid);
        }
        if value < target {
            lo = mid + 1;
            a.pointer("lo", lo);
        } else {
            hi = mid - 1;
            a.pointer("hi", hi);
        }
        a.range("search", lo, hi);
    }
    a.pointer("mid", -1);
    t.note("The search range is empty: the target is not in the array");
    None
}

pub fn run(input: &Json, t: &Tracer) {
    let a = t.array("a", input["values"].as_i64_vec());
    binary_search(&a, t, input["target"].as_i64());
}
