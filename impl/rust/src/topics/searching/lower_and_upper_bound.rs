//! Lower and upper bound: where a run of equal values starts and ends in a sorted array.

use algoviz::prelude::*;

/// Return the first index whose value is not less than target (a.size() if none).
fn lower_bound(a: &TracedArray, target: i64) -> i64 {
    let mut lo: i64 = 0;
    let mut hi = a.size() as i64;
    a.range("search", lo, hi - 1);
    a.pointer("lo", lo);
    a.pointer("hi", hi);
    while lo < hi {
        let mid = lo + (hi - lo) / 2;
        a.pointer("mid", mid);
        if a.get(mid) < target {
            lo = mid + 1;
            a.pointer("lo", lo);
        } else {
            hi = mid;
            a.pointer("hi", hi);
        }
        a.range("search", lo, hi - 1);
    }
    a.pointer("mid", -1);
    lo
}

/// Return the first index whose value is greater than target (a.size() if none).
fn upper_bound(a: &TracedArray, target: i64) -> i64 {
    let mut lo: i64 = 0;
    let mut hi = a.size() as i64;
    a.range("search", lo, hi - 1);
    a.pointer("lo", lo);
    a.pointer("hi", hi);
    while lo < hi {
        let mid = lo + (hi - lo) / 2;
        a.pointer("mid", mid);
        if a.get(mid) <= target {
            lo = mid + 1;
            a.pointer("lo", lo);
        } else {
            hi = mid;
            a.pointer("hi", hi);
        }
        a.range("search", lo, hi - 1);
    }
    a.pointer("mid", -1);
    lo
}

/// Return (lower, upper): the values equal to target are exactly a[lower .. upper-1].
fn equal_range(a: &TracedArray, t: &Tracer, target: i64) -> (i64, i64) {
    t.set("target", target);
    t.note("Lower bound: find the first value that is not less than the target");
    let lower = lower_bound(a, target);
    a.pointer("lower", lower);
    t.note("Upper bound: find the first value that is greater than the target");
    let upper = upper_bound(a, target);
    a.pointer("upper", upper);
    a.pointer("lo", -1);
    a.pointer("hi", -1);
    t.set("count", upper - lower);
    for i in lower..upper {
        a.mark(i, "path");
    }
    if lower == upper {
        t.note("The target is absent: both bounds are the position where it would be inserted");
    }
    (lower, upper)
}

pub fn run(input: &Json, t: &Tracer) {
    let a = t.array("a", input["values"].as_i64_vec());
    equal_range(&a, t, input["target"].as_i64());
}
