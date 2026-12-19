//! Cocktail shaker sort: bubble sort with passes in both directions, so small values travel as fast as large ones.

use algoviz::prelude::*;

fn cocktail_shaker_sort(a: &mut TracedArray, t: &Tracer) {
    let mut start: i64 = 0;
    let mut end = a.size() as i64 - 1; // everything outside start..end is in its final position
    let mut passes = 0;
    while start < end {
        a.range("unsorted", start, end);
        let mut swapped = false;
        for j in start..end {
            // left to right: carry the largest value to the end
            if a.less(j + 1, j) {
                a.swap(j, j + 1);
                swapped = true;
            }
        }
        a.mark(end, "done");
        end -= 1;
        passes += 1;
        t.set("passes", passes);
        if !swapped || start == end {
            break;
        }

        a.range("unsorted", start, end);
        swapped = false;
        for j in (start + 1..=end).rev() {
            // right to left: carry the smallest value to the start
            if a.less(j, j - 1) {
                a.swap(j - 1, j);
                swapped = true;
            }
        }
        a.mark(start, "done");
        start += 1;
        passes += 1;
        t.set("passes", passes);
        if !swapped {
            break;
        }
    }
    a.range("unsorted", 0, -1);
    for i in start..=end {
        // no swap in the last pass: the rest is in order too
        a.mark(i, "done");
    }
}

pub fn run(input: &Json, t: &Tracer) {
    let mut a = t.array("a", input["values"].as_i64_vec());
    cocktail_shaker_sort(&mut a, t);
}
