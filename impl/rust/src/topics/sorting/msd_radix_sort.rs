//! MSD radix sort in base 10: split the values by leading digit, then sort each group by the next digit.

use algoviz::prelude::*;

const BASE: i64 = 10;

/// Sort a[lo..hi], whose values agree on every digit above `place`.
fn sort(a: &mut TracedArray, count: &mut TracedArray, aux: &mut TracedArray, t: &Tracer, lo: i64, hi: i64, place: i64) {
    if lo > hi {
        return;
    }
    a.range("group", lo, hi);
    if lo == hi || place == 0 {
        // one value, or no digits left to tell them apart
        for i in lo..=hi {
            a.mark(i, "done");
        }
        return;
    }
    t.enter("sort", &[("lo", lo.into()), ("hi", hi.into()), ("place", place.into())]);
    for i in lo..=hi {
        // count how many values have each digit
        let d = a.get(i) / place % BASE;
        let seen = count.get(d);
        count.set(d, seen + 1);
    }
    let mut start = vec![0i64; (BASE + 1) as usize]; // where each digit's block starts, counted from lo; start[BASE] is the end
    for d in 0..BASE as usize {
        // turn each count into the position where that digit's block starts
        let occurrences = count.get(d);
        if occurrences > 0 {
            count.set(d, start[d]);
        }
        start[d + 1] = start[d] + occurrences;
    }
    for i in lo..=hi {
        // place each value at the next free position of its digit's block
        let v = a.get(i);
        let d = v / place % BASE;
        let position = count.get(d);
        aux.set(lo + position, v);
        count.set(d, position + 1);
    }
    for i in lo..=hi {
        // copy back
        let v = aux.get(i);
        a.set(i, v);
    }
    for d in 0..BASE as usize {
        // clear the counts for the next call
        if start[d + 1] > start[d] {
            count.set(d, 0);
        }
    }
    for d in 0..BASE as usize {
        // each block agrees on one more digit: sort it by the next one
        sort(a, count, aux, t, lo + start[d], lo + start[d + 1] - 1, place / BASE);
    }
    t.exit();
}

/// Sort a, whose values are integers in 0..largest. Shorter values have leading zeros.
fn msd_radix_sort(a: &mut TracedArray, t: &Tracer, largest: i64) {
    let mut count = t.array("count", vec![0; BASE as usize]);
    let mut aux = t.array("aux", vec![0; a.size()]);
    let mut place = 1; // the place value of the leading digit of the largest value
    while place <= largest / BASE {
        place *= BASE;
    }
    let n = a.size() as i64;
    sort(a, &mut count, &mut aux, t, 0, n - 1, place);
    a.range("group", 0, -1);
}

pub fn run(input: &Json, t: &Tracer) {
    let mut a = t.array("a", input["values"].as_i64_vec());
    let largest = a.values().iter().copied().max().unwrap_or(0);
    msd_radix_sort(&mut a, t, largest);
}
