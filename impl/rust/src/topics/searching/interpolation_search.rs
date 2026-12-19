//! Interpolation search: guess where the target is from the values at the two ends.

use algoviz::prelude::*;

/// Return an index of target in the sorted array a, or None if it is absent.
fn interpolation_search(a: &TracedArray, t: &Tracer, target: i64) -> Option<i64> {
    t.set("target", target);
    let mut lo: i64 = 0;
    let mut hi = a.size() as i64 - 1;
    a.range("search", lo, hi);
    a.pointer("lo", lo);
    a.pointer("hi", hi);
    while lo <= hi {
        let low = a.get(lo);
        let high = a.get(hi);
        if target < low || target > high {
            break;
        }
        let probe = if low == high {
            lo // every value left equals the target; also avoids dividing by zero
        } else {
            lo + (target - low) * (hi - lo) / (high - low)
        };
        a.pointer("probe", probe);
        let value = a.get(probe);
        if value == target {
            a.mark(probe, "path");
            return Some(probe);
        }
        if value < target {
            lo = probe + 1;
            a.pointer("lo", lo);
        } else {
            hi = probe - 1;
            a.pointer("hi", hi);
        }
        a.range("search", lo, hi);
    }
    a.pointer("probe", -1);
    t.note("The target is outside the values that remain: it is not in the array");
    None
}

pub fn run(input: &Json, t: &Tracer) {
    let a = t.array("a", input["values"].as_i64_vec());
    interpolation_search(&a, t, input["target"].as_i64());
}
