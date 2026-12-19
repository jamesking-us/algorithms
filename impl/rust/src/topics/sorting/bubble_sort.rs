//! Bubble sort, stopping early when a pass makes no swap.

use algoviz::prelude::*;

fn bubble_sort(a: &mut TracedArray) {
    let mut end = a.size() as i64 - 1; // everything after `end` is in its final position
    let mut swapped = true;
    while end > 0 && swapped {
        swapped = false;
        for j in 0..end {
            if a.less(j + 1, j) {
                a.swap(j, j + 1);
                swapped = true;
            }
        }
        a.mark(end, "done");
        end -= 1;
    }
    // no swap in the last pass: the rest is in order too
    for i in (0..=end).rev() {
        a.mark(i, "done");
    }
}

pub fn run(input: &Json, t: &Tracer) {
    let mut a = t.array("a", input["values"].as_i64_vec());
    bubble_sort(&mut a);
}
