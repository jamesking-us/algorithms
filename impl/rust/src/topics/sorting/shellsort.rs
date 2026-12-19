//! Shellsort with Knuth's gap sequence (..., 40, 13, 4, 1).

use algoviz::prelude::*;

fn shellsort(a: &mut TracedArray, t: &Tracer) {
    let n = a.size() as i64;
    let mut gap = 1;
    while gap < n / 3 {
        gap = 3 * gap + 1; // 1, 4, 13, 40, ...
    }
    while gap >= 1 {
        t.set("gap", gap);
        // Insertion sort, but comparing and swapping values `gap` positions apart.
        for i in gap..n {
            let mut j = i;
            while j >= gap && a.less(j, j - gap) {
                a.swap(j - gap, j);
                j -= gap;
            }
        }
        gap /= 3;
    }
    for i in 0..n {
        a.mark(i, "done");
    }
}

pub fn run(input: &Json, t: &Tracer) {
    let mut a = t.array("a", input["values"].as_i64_vec());
    shellsort(&mut a, t);
}
