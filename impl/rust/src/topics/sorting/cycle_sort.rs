//! Cycle sort: write every value straight into its final place, following the cycles of the permutation.

use algoviz::prelude::*;

/// The final position of `value`: `start` plus the number of smaller values after `start`.
fn find_place(a: &TracedArray, start: i64, value: i64) -> i64 {
    let mut place = start;
    for i in start + 1..a.size() as i64 {
        if a.get(i) < value {
            place += 1;
        }
    }
    a.pointer("place", place);
    place
}

fn cycle_sort(a: &mut TracedArray, t: &Tracer) {
    let n = a.size() as i64;
    let mut item = t.array("item", vec![0]); // the value in hand, on its way to its place
    item.extent(0, 1); // empty for now
    let mut writes = 0; // writes into a
    t.set("writes", writes);
    for start in 0..n - 1 {
        let mut value = a.get(start);
        let mut place = find_place(a, start, value);
        if place == start {
            a.mark(start, "done"); // already where it belongs
            continue;
        }
        item.set(0, value);
        a.mark(start, "active"); // its slot is free until the cycle comes back round to it
        loop {
            let mut displaced = a.get(place);
            while displaced == value {
                // a copy is already there: step past it, so each copy gets a slot
                place += 1;
                a.pointer("place", place);
                displaced = a.get(place);
            }
            a.set(place, value);
            a.mark(place, "done");
            writes += 1;
            t.set("writes", writes);
            if place == start {
                item.extent(0, 1); // the cycle is closed: nothing left in hand
                break;
            }
            value = displaced;
            item.set(0, value);
            place = find_place(a, start, value);
        }
    }
    a.pointer("place", -1);
    if n > 0 {
        a.mark(n - 1, "done"); // the one value left is the largest
    }
}

pub fn run(input: &Json, t: &Tracer) {
    let mut a = t.array("a", input["values"].as_i64_vec());
    cycle_sort(&mut a, t);
}
