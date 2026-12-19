//! Gnome sort: one position that steps forward past values in order and steps back after each swap.

use algoviz::prelude::*;

fn gnome_sort(a: &mut TracedArray) {
    let n = a.size() as i64;
    let mut pos = 0; // a[0..pos-1] is always sorted
    let mut furthest = 0; // the furthest the gnome has been: a[furthest] is the value joining the sorted part
    while pos < n {
        a.pointer("gnome", pos);
        if pos > furthest {
            furthest = pos;
            a.range("prefix", 0, furthest);
        }
        if pos == 0 || !a.less(pos, pos - 1) {
            pos += 1; // in order with its left neighbour: step forward
        } else {
            a.swap(pos - 1, pos);
            pos -= 1; // out of order: swap, and step back to look at the value again
        }
    }
    a.pointer("gnome", -1);
    a.range("prefix", 0, -1);
    for i in 0..n {
        a.mark(i, "done");
    }
}

pub fn run(input: &Json, t: &Tracer) {
    let mut a = t.array("a", input["values"].as_i64_vec());
    gnome_sort(&mut a);
}
