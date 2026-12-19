//! Insertion sort: grow a sorted prefix by sinking each new value into place.

use algoviz::prelude::*;

fn insertion_sort(a: &mut TracedArray) {
    let n = a.size() as i64;
    for i in 1..n {
        a.range("prefix", 0, i); // a[0..i-1] is sorted; a[i] joins it
        let mut j = i;
        while j > 0 && a.less(j, j - 1) {
            a.swap(j - 1, j);
            j -= 1;
        }
    }
    a.range("prefix", 0, -1);
    for i in 0..n {
        a.mark(i, "done");
    }
}

pub fn run(input: &Json, t: &Tracer) {
    let mut a = t.array("a", input["values"].as_i64_vec());
    insertion_sort(&mut a);
}
