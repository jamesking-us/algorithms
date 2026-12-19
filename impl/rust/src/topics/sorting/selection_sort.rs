//! Selection sort: repeatedly move the smallest remaining value to the front.

use algoviz::prelude::*;

fn selection_sort(a: &mut TracedArray) {
    let n = a.size() as i64;
    for i in 0..n - 1 {
        let mut smallest = i;
        a.pointer("smallest", smallest);
        for j in i + 1..n {
            if a.less(j, smallest) {
                smallest = j;
                a.pointer("smallest", smallest);
            }
        }
        a.swap(i, smallest);
        a.mark(i, "done");
    }
    a.pointer("smallest", -1);
    if n > 0 {
        a.mark(n - 1, "done"); // the one value left is the largest
    }
}

pub fn run(input: &Json, t: &Tracer) {
    let mut a = t.array("a", input["values"].as_i64_vec());
    selection_sort(&mut a);
}
