//! Binary insertion sort: find each value's place in the sorted prefix by binary search, then shift to make room.

use algoviz::prelude::*;

fn binary_insertion_sort(a: &mut TracedArray, t: &Tracer) {
    let n = a.size() as i64;
    let mut probes = 0; // comparisons made by the binary searches
    let mut shifts = 0; // values moved one place right
    let mut linear = 0; // comparisons plain insertion sort would have made, for contrast
    for i in 1..n {
        a.range("prefix", 0, i); // a[0..i-1] is sorted; a[i] joins it
        a.pointer("key", i);
        // Binary search a[0..i-1] for the first value larger than a[i]: the new value goes just before it,
        // after any equal values, which keeps the sort stable.
        let mut lo = 0;
        let mut hi = i;
        while lo < hi {
            a.range("search", lo, hi - 1);
            let mid = lo + (hi - lo) / 2;
            a.pointer("mid", mid);
            probes += 1;
            t.set("probes", probes);
            if a.less(i, mid) {
                hi = mid;
            } else {
                lo = mid + 1;
            }
        }
        a.pointer("mid", -1);
        a.range("search", 0, -1);
        linear += i - lo + if lo > 0 { 1 } else { 0 }; // one per larger value passed, and one to stop
        t.set("comparisons by scanning", linear);
        // Shift a[lo..i-1] one place right and drop the held value into the gap.
        if lo < i {
            let key = a.get(i);
            for j in (lo + 1..=i).rev() {
                let moved = a.get(j - 1);
                a.set(j, moved);
                shifts += 1;
            }
            t.set("shifts", shifts);
            a.set(lo, key);
        }
    }
    a.pointer("key", -1);
    a.range("prefix", 0, -1);
    for i in 0..n {
        a.mark(i, "done");
    }
}

pub fn run(input: &Json, t: &Tracer) {
    let mut a = t.array("a", input["values"].as_i64_vec());
    binary_insertion_sort(&mut a, t);
}
