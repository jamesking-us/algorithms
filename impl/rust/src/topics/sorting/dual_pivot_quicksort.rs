//! Dual-pivot quicksort (Yaroslavskiy): two pivots split each range into three parts.

use algoviz::prelude::*;

fn sort(a: &mut TracedArray, t: &Tracer, lo: i64, hi: i64) {
    t.enter("sort", &[("lo", lo.into()), ("hi", hi.into())]);
    a.range("subarray", lo, hi);
    if lo < hi {
        // The pivots are p = a[lo] and q = a[hi], with p <= q. Throughout the loop:
        //   a[lo+1..lt-1] < p,  p <= a[lt..k-1] <= q,  a[k..gt] not examined yet,  a[gt+1..hi-1] > q.
        if a.less(hi, lo) {
            a.swap(lo, hi);
        }
        a.mark(lo, "pivot");
        a.mark(hi, "pivot");
        let mut lt = lo + 1;
        let mut k = lo + 1;
        let mut gt = hi - 1;
        a.pointer("lt", lt);
        a.pointer("gt", gt);
        while k <= gt {
            a.pointer("k", k);
            if a.less(k, lo) {
                // smaller than p: swap it to the left part
                a.swap(k, lt);
                lt += 1;
                a.pointer("lt", lt);
            } else if a.less(hi, k) {
                // larger than q: find a value from the right end that is not
                while k < gt && a.less(hi, gt) {
                    gt -= 1;
                    a.pointer("gt", gt);
                }
                a.swap(k, gt);
                gt -= 1;
                a.pointer("gt", gt);
                if a.less(k, lo) {
                    // the value that came back may belong on the left
                    a.swap(k, lt);
                    lt += 1;
                    a.pointer("lt", lt);
                }
            }
            k += 1;
        }
        a.pointer("k", -1);
        a.pointer("lt", -1);
        a.pointer("gt", -1);
        lt -= 1;
        gt += 1;
        a.swap(lo, lt); // the pivots move between the parts, to their final places
        a.swap(hi, gt);
        a.mark(lo, "idle");
        a.mark(hi, "idle");
        a.mark(lt, "done");
        a.mark(gt, "done");
        sort(a, t, lo, lt - 1);
        sort(a, t, lt + 1, gt - 1);
        sort(a, t, gt + 1, hi);
    } else if lo == hi {
        a.mark(lo, "done");
    }
    t.exit();
}

fn dual_pivot_quicksort(a: &mut TracedArray, t: &Tracer) {
    let n = a.size() as i64;
    sort(a, t, 0, n - 1);
    a.range("subarray", 0, -1);
}

pub fn run(input: &Json, t: &Tracer) {
    let mut a = t.array("a", input["values"].as_i64_vec());
    dual_pivot_quicksort(&mut a, t);
}
