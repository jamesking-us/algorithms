//! Quicksort with Lomuto partitioning (last element as pivot).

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

fn sort(a: &mut TracedArray, t: &Tracer, lo: i64, hi: i64) {
    t.enter("sort", &[("lo", lo.into()), ("hi", hi.into())]);
    a.range("subarray", lo, hi);
    if lo < hi {
        let p = partition(a, lo, hi);
        sort(a, t, lo, p - 1);
        sort(a, t, p + 1, hi);
    } else if lo == hi {
        a.mark(lo, "done");
    }
    t.exit();
}

fn quicksort(a: &mut TracedArray, t: &Tracer) {
    let n = a.size() as i64;
    sort(a, t, 0, n - 1);
}

pub fn run(input: &Json, t: &Tracer) {
    let mut a = t.array("a", input["values"].as_i64_vec());
    quicksort(&mut a, t);
}
