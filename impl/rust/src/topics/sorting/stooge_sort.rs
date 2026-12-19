//! Stooge sort: sort the first two thirds, then the last two thirds, then the first two thirds again.

use algoviz::prelude::*;

/// Sort a[lo..hi].
fn sort(a: &mut TracedArray, t: &Tracer, lo: i64, hi: i64) {
    t.enter("sort", &[("lo", lo.into()), ("hi", hi.into())]);
    a.range("part", lo, hi);
    if a.less(hi, lo) {
        a.swap(lo, hi);
    }
    if hi - lo + 1 > 2 {
        let third = (hi - lo + 1) / 3;
        sort(a, t, lo, hi - third); // first two thirds
        sort(a, t, lo + third, hi); // last two thirds: the largest third is now in place
        sort(a, t, lo, hi - third); // first two thirds again
    }
    t.exit();
}

fn stooge_sort(a: &mut TracedArray, t: &Tracer) {
    if a.size() > 0 {
        let n = a.size() as i64;
        sort(a, t, 0, n - 1);
    }
    a.range("part", 0, -1);
    for i in 0..a.size() {
        a.mark(i, "done");
    }
}

pub fn run(input: &Json, t: &Tracer) {
    let mut a = t.array("a", input["values"].as_i64_vec());
    stooge_sort(&mut a, t);
}
