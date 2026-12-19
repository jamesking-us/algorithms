//! Heapsort: build a max-heap in the array, then repeatedly move its largest value to the end.

use algoviz::prelude::*;

/// Let a[i] sink until neither child is larger. The heap is a[0..n-1]; i's children are 2i+1 and 2i+2.
fn sift_down(a: &mut TracedArray, mut i: i64, n: i64) {
    while 2 * i + 1 < n {
        let mut child = 2 * i + 1;
        if child + 1 < n && a.less(child, child + 1) {
            child += 1; // the larger of the two children
        }
        if !a.less(i, child) {
            break;
        }
        a.swap(i, child);
        i = child;
    }
}

fn heapsort(a: &mut TracedArray, t: &Tracer) {
    let n = a.size() as i64;
    t.note("Build a max-heap: sift down every parent, from the last one back to the root");
    a.range("heap", 0, n - 1);
    for i in (0..n / 2).rev() {
        sift_down(a, i, n);
    }
    t.note("Repeat: swap the largest value to the end of the heap, shrink the heap, repair it");
    for end in (1..n).rev() {
        a.swap(0, end);
        a.mark(end, "done");
        a.range("heap", 0, end - 1);
        sift_down(a, 0, end);
    }
    a.range("heap", 0, -1);
    if n > 0 {
        a.mark(0, "done");
    }
}

pub fn run(input: &Json, t: &Tracer) {
    let mut a = t.array_with_layout("a", input["values"].as_i64_vec(), "heap");
    heapsort(&mut a, t);
}
