//! Flashsort: guess each value's class from where it lies between the minimum and maximum, move every value
//! into its class's block by following cycles, then finish with insertion sort.

use algoviz::prelude::*;

/// Sort a into rising order with m = classes.cols() classes. Row 0 of `classes` counts the values in
/// each class; row 1 then holds the end of each class's block, which moves down as the block fills.
fn flashsort(a: &mut TracedArray, classes: &mut TracedGrid, t: &Tracer) {
    let n = a.size() as i64;
    let m = classes.cols() as i64;
    if n < 2 {
        return;
    }
    // 1. Find the smallest and the largest value.
    let mut lo_at = 0;
    let mut hi_at = 0;
    a.pointer("min", 0);
    a.pointer("max", 0);
    for i in 1..n {
        if a.less(i, lo_at) {
            lo_at = i;
            a.pointer("min", i);
        }
        if a.less(hi_at, i) {
            hi_at = i;
            a.pointer("max", i);
        }
    }
    let low = a.get(lo_at);
    let high = a.get(hi_at);
    a.pointer("min", -1);
    a.pointer("max", -1);
    if low == high {
        t.note("Every value is the same: nothing to do");
        return;
    }

    // Linear interpolation: the minimum is in class 0, the maximum in class m - 1.
    let klass = |value: i64| (m - 1) * (value - low) / (high - low);

    // 2. Count the values in each class.
    t.note(format!("Class of v = {} * (v - {low}) / ({high} - {low}), rounded down", m - 1));
    for k in 0..m {
        classes.set(0, k, 0);
    }
    for i in 0..n {
        let value = a.get(i);
        let k = klass(value);
        let count = classes.get(0, k);
        classes.set(0, k, count + 1);
    }
    // 3. Prefix sums: the block for class k ends just before position end[k].
    t.note("Add up the counts: each class's block ends where the next one begins");
    let mut total = 0;
    for k in 0..m {
        let count = classes.get(0, k);
        total += count;
        classes.set(1, k, total);
    }
    // 4. Permute in cycles. Take a value, drop it at the top of its class's block, pick up what was there,
    //    and carry on until the cycle comes back to where it started.
    t.note("Move each value into its class's block, carrying the value it displaces onwards");
    a.swap(0, hi_at); // the maximum goes first, so the first cycle starts from a value of class m - 1
    let mut moves = 0;
    let mut start = 0;
    let mut k = m - 1;
    while moves < n - 1 {
        // A position at or past the end of its value's block has been filled already: move on to one that is not.
        while start > classes.value(1, k) - 1 {
            start += 1;
            k = klass(a.get(start));
        }
        a.pointer("cycle", start);
        let mut flash = a.get(start);
        while start != classes.value(1, k) {
            t.set("carrying", flash);
            k = klass(flash);
            let slot = classes.get(1, k) - 1;
            classes.set(1, k, slot);
            a.pointer("slot", slot);
            let held = a.get(slot);
            a.set(slot, flash);
            flash = held;
            moves += 1;
        }
        t.set("carrying", Json::Null); // the cycle closed: the value left in hand was the one it started from
        a.pointer("slot", -1);
    }
    a.pointer("cycle", -1);
    // 5. Each value is now in its class's block; insertion sort puts each block in order.
    t.note("Every value is in its class's block: insertion sort finishes the job");
    for i in 1..n {
        a.range("insertion sort", 0, i);
        let mut j = i;
        while j > 0 && a.less(j, j - 1) {
            a.swap(j - 1, j);
            j -= 1;
        }
    }
    a.range("insertion sort", 0, -1);
    for i in 0..n {
        a.mark(i, "done");
    }
}

pub fn run(input: &Json, t: &Tracer) {
    let m = input["classes"].as_i64();
    let mut a = t.array("a", input["values"].as_i64_vec());
    let cols: Vec<String> = (0..m).map(|k| k.to_string()).collect();
    let mut classes = t.table("classes", &["count", "end"], &cols);
    flashsort(&mut a, &mut classes, t);
}
