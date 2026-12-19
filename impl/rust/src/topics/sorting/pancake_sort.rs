//! Pancake sort: sort using only prefix reversals ("flips"), bringing the largest value to the top and then to the bottom.

use algoviz::prelude::*;

/// Reverse a[0..k], the only move allowed: a spatula under pancake k turns over everything above it.
fn flip(a: &mut TracedArray, k: i64) {
    a.range("flip", 0, k);
    let mut i = 0;
    let mut j = k;
    while i < j {
        a.swap(i, j);
        i += 1;
        j -= 1;
    }
    a.range("flip", 0, -1);
}

fn pancake_sort(a: &mut TracedArray, t: &Tracer) {
    let mut flips = 0;
    t.set("flips", flips);
    for size in (2..=a.size() as i64).rev() {
        // a[size..] is sorted and final
        a.range("stack", 0, size - 1);
        let mut largest = 0;
        a.pointer("largest", largest);
        for i in 1..size {
            if a.less(largest, i) {
                largest = i;
                a.pointer("largest", largest);
            }
        }
        a.pointer("largest", -1);
        if largest != size - 1 {
            if largest != 0 {
                flip(a, largest); // the largest value to the front...
                flips += 1;
                t.set("flips", flips);
            }
            flip(a, size - 1); // ...and from there to the end of the stack
            flips += 1;
            t.set("flips", flips);
        }
        a.mark(size - 1, "done");
    }
    a.range("stack", 0, -1);
    if a.size() > 0 {
        a.mark(0, "done");
    }
}

pub fn run(input: &Json, t: &Tracer) {
    let mut a = t.array("a", input["values"].as_i64_vec());
    pancake_sort(&mut a, t);
}
