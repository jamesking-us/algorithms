//! LSD radix sort in base 10: a stable counting sort on each digit, least significant first.

use algoviz::prelude::*;

const BASE: i64 = 10;

/// Reorder a by one decimal digit, keeping values with the same digit in their current order.
fn sort_by_digit(a: &mut TracedArray, count: &mut TracedArray, output: &mut TracedArray, place: i64) {
    let n = a.size() as i64;
    for i in 0..n {
        // count how many values have each digit
        let d = a.get(i) / place % BASE;
        count.set(d, count.get(d) + 1);
    }
    let mut start = 0;
    for d in 0..BASE {
        // turn each count into the position where that digit's block starts
        let occurrences = count.get(d);
        count.set(d, start);
        start += occurrences;
    }
    for i in 0..n {
        // place each value at the next free position of its digit's block
        let v = a.get(i);
        let d = v / place % BASE;
        let position = count.get(d);
        output.set(position, v);
        output.mark(position, "visited");
        count.set(d, position + 1);
    }
    for i in 0..n {
        // copy back
        a.set(i, output.get(i));
        output.mark(i, "idle");
    }
    for d in 0..BASE {
        // clear the counts for the next digit
        count.set(d, 0);
    }
}

/// Sort a, whose values must all be integers in 0..largest.
fn radix_sort(a: &mut TracedArray, t: &Tracer, largest: i64) {
    let mut count = t.array("count", vec![0; BASE as usize]);
    let mut output = t.array("output", vec![0; a.size()]);
    let mut place = 1; // 1 selects the ones digit, 10 the tens, 100 the hundreds, ...
    while place <= largest {
        t.set("place", place);
        sort_by_digit(a, &mut count, &mut output, place);
        place *= BASE;
    }
    for i in 0..a.size() {
        a.mark(i, "done");
    }
}

pub fn run(input: &Json, t: &Tracer) {
    let values = input["values"].as_i64_vec();
    let largest = values.iter().copied().max().unwrap_or(0);
    let mut a = t.array("a", values);
    radix_sort(&mut a, t, largest);
}
