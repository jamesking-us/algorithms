//! Search in a rotated sorted array: binary search, deciding at each step which half is still in sorted order.

use algoviz::prelude::*;

/// Return the index of target in a, or -1 if it is absent.
/// a is a rising array of distinct values that has been rotated: some prefix was moved to the end.
fn rotated_search(a: &TracedArray, t: &Tracer, target: i64) -> i64 {
    t.set("target", target);
    let mut lo: i64 = 0;
    let mut hi = a.size() as i64 - 1;
    a.range("search", lo, hi);
    while lo <= hi {
        let old_lo = lo;
        let old_hi = hi;
        let mid = lo + (hi - lo) / 2;
        a.pointer("mid", mid);
        let value = a.get(mid);
        if value == target {
            a.mark(mid, "path");
            a.range("sorted half", 0, -1);
            return mid;
        }
        let first = a.get(lo);
        if first <= value {
            // a[lo..mid] rises: the break, if any, is to the right of mid.
            a.range("sorted half", lo, mid);
            if first <= target && target < value {
                t.note(format!("a[{lo}..{mid}] is sorted and {first} <= {target} < {value}: keep the left half"));
                hi = mid - 1;
            } else {
                t.note(format!(
                    "a[{lo}..{mid}] is sorted but {target} is not between {first} and {value}: keep the right half"
                ));
                lo = mid + 1;
            }
        } else {
            // The break is in a[lo..mid], so a[mid..hi] rises.
            let last = a.get(hi);
            a.range("sorted half", mid, hi);
            if value < target && target <= last {
                t.note(format!("a[{mid}..{hi}] is sorted and {value} < {target} <= {last}: keep the right half"));
                lo = mid + 1;
            } else {
                t.note(format!(
                    "a[{mid}..{hi}] is sorted but {target} is not between {value} and {last}: keep the left half"
                ));
                hi = mid - 1;
            }
        }
        for i in old_lo..=old_hi {
            if i < lo || i > hi {
                a.mark(i, "rejected");
            }
        }
        a.range("search", lo, hi);
    }
    a.pointer("mid", -1);
    a.range("sorted half", 0, -1);
    t.note("The search range is empty: the target is not in the array");
    -1
}

pub fn run(input: &Json, t: &Tracer) {
    let a = t.array("a", input["values"].as_i64_vec());
    rotated_search(&a, t, input["target"].as_i64());
}
