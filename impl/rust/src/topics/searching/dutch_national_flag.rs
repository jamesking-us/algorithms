//! Dutch national flag: sort an array of 0s, 1s and 2s in one pass with three pointers.

use algoviz::prelude::*;

/// Rearrange a, whose values are 0, 1 and 2, into all 0s, then all 1s, then all 2s.
///
/// a[0 .. low-1] holds 0s, a[low .. mid-1] holds 1s, a[mid .. high] is not yet looked at,
/// and a[high+1 .. n-1] holds 2s.
fn three_way_partition(a: &mut TracedArray) {
    let mut low: i64 = 0;
    let mut mid: i64 = 0;
    let mut high = a.size() as i64 - 1;
    a.range("unknown", mid, high);
    a.pointer("low", low);
    a.pointer("mid", mid);
    a.pointer("high", high);
    while mid <= high {
        let value = a.get(mid);
        if value == 0 {
            a.swap(low, mid); // the 0 joins the 0s; the 1 it displaces moves to the end of the 1s
            a.mark(mid, "visited");
            a.mark(low, "done");
            low += 1;
            mid += 1;
            a.pointer("low", low);
            a.pointer("mid", mid);
        } else if value == 1 {
            a.mark(mid, "visited");
            mid += 1;
            a.pointer("mid", mid);
        } else {
            a.swap(mid, high); // the 2 joins the 2s; what comes back is not yet looked at
            a.mark(high, "done");
            high -= 1;
            a.pointer("high", high);
        }
        a.range("unknown", mid, high);
    }
}

pub fn run(input: &Json, t: &Tracer) {
    let mut a = t.array("a", input["values"].as_i64_vec());
    three_way_partition(&mut a);
}
