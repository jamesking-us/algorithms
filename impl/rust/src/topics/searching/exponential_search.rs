//! Exponential search: double a bound until it reaches the target, then binary search.

use algoviz::prelude::*;

/// Return an index of target within a[lo .. hi], or None if it is absent.
fn binary_search(a: &TracedArray, t: &Tracer, target: i64, mut lo: i64, mut hi: i64) -> Option<i64> {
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

/// Return an index of target in the sorted array a, or None if it is absent.
fn exponential_search(a: &TracedArray, t: &Tracer, target: i64) -> Option<i64> {
    t.set("target", target);
    let n = a.size() as i64;
    let mut bound = 1;
    a.pointer("bound", bound);
    while bound < n && a.get(bound) < target {
        bound *= 2;
        a.pointer("bound", bound);
    }
    a.pointer("bound", -1);
    binary_search(a, t, target, bound / 2, bound.min(n - 1))
}

pub fn run(input: &Json, t: &Tracer) {
    let a = t.array("a", input["values"].as_i64_vec());
    exponential_search(&a, t, input["target"].as_i64());
}
