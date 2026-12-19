//! Comb sort: bubble sort over values a gap apart, the gap shrinking by a factor of 1.3 until it is 1.

use algoviz::prelude::*;

fn comb_sort(a: &mut TracedArray, t: &Tracer) {
    let n = a.size() as i64;
    let mut gap = n;
    let mut done = false;
    while !done {
        gap = gap * 10 / 13; // divide by 1.3, in integers so that every language agrees
        if gap <= 1 {
            gap = 1;
            done = true; // with gap 1 this is bubble sort: a pass without a swap ends it
        }
        t.set("gap", gap);
        for i in 0..n - gap {
            if a.less(i + gap, i) {
                a.swap(i, i + gap);
                done = false;
            }
        }
    }
    for i in 0..n {
        a.mark(i, "done");
    }
}

pub fn run(input: &Json, t: &Tracer) {
    let mut a = t.array("a", input["values"].as_i64_vec());
    comb_sort(&mut a, t);
}
