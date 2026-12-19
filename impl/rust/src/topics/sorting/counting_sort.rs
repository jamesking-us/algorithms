//! Counting sort: sort small non-negative integers without comparing them.

use algoviz::prelude::*;

/// Sort a, whose values must all be integers in 0..k.
fn counting_sort(a: &mut TracedArray, t: &Tracer, k: i64) {
    let n = a.size() as i64;
    let mut count = t.array("count", vec![0; (k + 1) as usize]);
    let mut output = t.array("output", vec![0; n as usize]);

    t.note("Count how many times each value occurs");
    for i in 0..n {
        let v = a.get(i);
        count.set(v, count.get(v) + 1);
    }

    t.note("Turn each count into the position where that value's block starts");
    let mut start = 0;
    for v in 0..=k {
        let occurrences = count.get(v);
        count.set(v, start);
        start += occurrences;
    }

    t.note("Place each value at the next free position of its block");
    for i in 0..n {
        let v = a.get(i);
        let position = count.get(v);
        output.set(position, v);
        output.mark(position, "done");
        count.set(v, position + 1);
    }

    t.note("Copy the sorted values back");
    for i in 0..n {
        a.set(i, output.get(i));
        a.mark(i, "done");
    }
}

pub fn run(input: &Json, t: &Tracer) {
    let values = input["values"].as_i64_vec();
    let largest = values.iter().copied().max().unwrap_or(0);
    let mut a = t.array("a", values);
    counting_sort(&mut a, t, largest);
}
