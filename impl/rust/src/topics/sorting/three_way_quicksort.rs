//! Quicksort with three-way partitioning (first element as pivot).

use algoviz::prelude::*;

fn sort(a: &mut TracedArray, t: &Tracer, lo: i64, hi: i64) {
    t.enter("sort", &[("lo", lo.into()), ("hi", hi.into())]);
    a.range("subarray", lo, hi);
    if lo < hi {
        // The pivot is the value that starts at a[lo]. Throughout the loop:
        //   a[lo..lt-1] < pivot,  a[lt..i-1] == pivot,  a[i..gt] not examined yet,  a[gt+1..hi] > pivot.
        let mut lt = lo;
        let mut i = lo + 1;
        let mut gt = hi;
        a.range("pivot block", lt, i - 1);
        while i <= gt {
            if a.less(i, lt) {
                // smaller: swap it in front of the pivot block
                a.swap(lt, i);
                lt += 1;
                i += 1;
                a.range("pivot block", lt, i - 1);
            } else if a.less(lt, i) {
                // larger: swap it to the far end
                a.swap(i, gt);
                gt -= 1;
            } else {
                // equal: the pivot block grows
                i += 1;
                a.range("pivot block", lt, i - 1);
            }
        }
        for k in lt..=gt {
            a.mark(k, "done");
        }
        a.range("pivot block", 0, -1);
        sort(a, t, lo, lt - 1);
        sort(a, t, gt + 1, hi);
    } else if lo == hi {
        a.mark(lo, "done");
    }
    t.exit();
}

fn three_way_quicksort(a: &mut TracedArray, t: &Tracer) {
    let n = a.size() as i64;
    sort(a, t, 0, n - 1);
    a.range("subarray", 0, -1);
}

pub fn run(input: &Json, t: &Tracer) {
    let mut a = t.array("a", input["values"].as_i64_vec());
    three_way_quicksort(&mut a, t);
}
