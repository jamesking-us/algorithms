//! Odd-even transposition sort: phases that compare disjoint neighbouring pairs, alternately starting at 0 and at 1.

use algoviz::prelude::*;

fn odd_even_sort(a: &mut TracedArray, t: &Tracer) {
    let n = a.size() as i64;
    let mut quiet = 0; // phases in a row without a swap: after two, every neighbouring pair is in order
    for phase in 0..n {
        // n phases always suffice
        let first = phase % 2; // pairs (0,1), (2,3), ... then (1,2), (3,4), ...
        t.set("phase", phase + 1);
        t.set("pairs", if first == 0 { "(0,1), (2,3), ..." } else { "(1,2), (3,4), ..." });
        let mut swapped = false;
        // The pairs of one phase share no position, so they could all be compared at the same time.
        let mut i = first;
        while i < n - 1 {
            if a.less(i + 1, i) {
                a.swap(i, i + 1);
                swapped = true;
            }
            i += 2;
        }
        quiet = if swapped { 0 } else { quiet + 1 };
        if quiet == 2 {
            break;
        }
    }
    for i in 0..n {
        a.mark(i, "done");
    }
}

pub fn run(input: &Json, t: &Tracer) {
    let mut a = t.array("a", input["values"].as_i64_vec());
    odd_even_sort(&mut a, t);
}
