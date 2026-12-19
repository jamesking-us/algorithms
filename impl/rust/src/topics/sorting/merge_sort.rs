//! Top-down merge sort with one auxiliary array.

use algoviz::prelude::*;

/// Merge the sorted runs a[lo..mid] and a[mid+1..hi] into one sorted run.
fn merge(a: &mut TracedArray, aux: &mut TracedArray, lo: i64, mid: i64, hi: i64) {
    let last = lo == 0 && hi == a.size() as i64 - 1; // the last merge puts every value in its final position
    a.range("subarray", lo, hi);
    aux.range("left run", lo, mid);
    aux.range("right run", mid + 1, hi);
    for k in lo..=hi {
        aux.set(k, a.get(k));
    }
    let mut i = lo;
    let mut j = mid + 1;
    for k in lo..=hi {
        // Take from the right run only if its value is strictly smaller, so equal values keep their order.
        if i > mid || (j <= hi && aux.less(j, i)) {
            a.set(k, aux.get(j));
            j += 1;
        } else {
            a.set(k, aux.get(i));
            i += 1;
        }
        if last {
            a.mark(k, "done");
        }
    }
}

fn sort(a: &mut TracedArray, aux: &mut TracedArray, t: &Tracer, lo: i64, hi: i64) {
    t.enter("sort", &[("lo", lo.into()), ("hi", hi.into())]);
    if lo < hi {
        let mid = lo + (hi - lo) / 2;
        sort(a, aux, t, lo, mid);
        sort(a, aux, t, mid + 1, hi);
        merge(a, aux, lo, mid, hi);
    }
    t.exit();
}

fn merge_sort(a: &mut TracedArray, t: &Tracer) {
    let mut aux = t.array("aux", a.to_vec()); // scratch space: each merge overwrites the part it uses
    let n = a.size() as i64;
    sort(a, &mut aux, t, 0, n - 1);
    a.range("subarray", 0, -1);
    aux.range("left run", 0, -1);
    aux.range("right run", 0, -1);
    if a.size() == 1 {
        a.mark(0, "done");
    }
}

pub fn run(input: &Json, t: &Tracer) {
    let mut a = t.array("a", input["values"].as_i64_vec());
    merge_sort(&mut a, t);
}
