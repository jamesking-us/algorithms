//! Timsort: find the runs that are already in order, then merge them, keeping the stack of runs balanced.

use algoviz::prelude::*;

#[derive(Clone, Copy)]
struct Run {
    start: i64,
    length: i64,
}

/// What the run at this height of the stack is called on screen: "1st run" is the bottom one.
fn run_name(depth: usize) -> String {
    const SUFFIXES: [&str; 3] = ["st", "nd", "rd"];
    format!("{}{} run", depth + 1, if depth < 3 { SUFFIXES[depth] } else { "th" })
}

fn lengths(runs: &[Run]) -> String {
    let mut text = String::new();
    for run in runs {
        if !text.is_empty() {
            text += ", ";
        }
        text += &run.length.to_string();
    }
    text
}

/// Length of the run that starts at lo. A strictly falling run is reversed, so every run ends up rising.
fn count_run(a: &mut TracedArray, t: &Tracer, lo: i64) -> i64 {
    let n = a.size() as i64;
    let mut hi = lo + 1;
    if hi == n {
        return 1;
    }
    if a.less(hi, lo) {
        // Falling. It must fall strictly: reversing a run that held equal values would swap their order.
        while hi + 1 < n && a.less(hi + 1, hi) {
            hi += 1;
        }
        t.note(format!("Positions {lo} to {hi} fall strictly: reverse them to make a rising run"));
        let (mut i, mut j) = (lo, hi);
        while i < j {
            a.swap(i, j);
            i += 1;
            j -= 1;
        }
    } else {
        while hi + 1 < n && !a.less(hi + 1, hi) {
            hi += 1;
        }
    }
    hi - lo + 1
}

/// Sort a[lo..hi], given that a[lo..start-1] is sorted already. (Real Timsort finds each place by binary search.)
fn insertion_sort(a: &mut TracedArray, lo: i64, hi: i64, start: i64) {
    for i in start..=hi {
        let mut j = i;
        while j > lo && a.less(j, j - 1) {
            a.swap(j - 1, j);
            j -= 1;
        }
    }
}

/// Merge the sorted runs a[lo..mid-1] and a[mid..hi]: copy both into the buffer and write them back in order.
fn merge(a: &mut TracedArray, buffer: &mut TracedArray, lo: i64, mid: i64, hi: i64) {
    let left = mid - lo;
    let count = hi - lo + 1;
    buffer.range("left run", 0, left - 1);
    buffer.range("right run", left, count - 1);
    for c in 0..count {
        buffer.set(c, a.get(lo + c));
    }
    let mut i = 0;
    let mut j = left;
    let mut k = lo;
    while i < left {
        // once the left run is used up, what remains of the right run is already in place
        // Take from the right run only if its value is strictly smaller, so equal values keep their order.
        if j < count && buffer.less(j, i) {
            a.set(k, buffer.get(j));
            j += 1;
        } else {
            a.set(k, buffer.get(i));
            i += 1;
        }
        k += 1;
    }
    buffer.range("left run", 0, -1);
    buffer.range("right run", 0, -1);
    buffer.extent(0, buffer.size());
}

/// Merge runs[k] with runs[k + 1], the run that follows it in the array, and close the gap in the stack.
fn merge_at(a: &mut TracedArray, buffer: &mut TracedArray, t: &Tracer, runs: &mut Vec<Run>, k: usize) {
    let left = runs[k];
    let right = runs[k + 1];
    merge(a, buffer, left.start, right.start, right.start + right.length - 1);
    runs[k] = Run { start: left.start, length: left.length + right.length };
    runs.remove(k + 1);
    let depth = runs.len();
    a.range(&run_name(depth), 0, -1);
    for i in k..depth {
        a.range(&run_name(i), runs[i].start, runs[i].start + runs[i].length - 1);
    }
    t.set("run lengths", lengths(runs));
}

/// Merge until, reading down the stack, each run is longer than the one above it
/// and longer than the two above it together.
fn merge_collapse(a: &mut TracedArray, buffer: &mut TracedArray, t: &Tracer, runs: &mut Vec<Run>) {
    while runs.len() > 1 {
        let mut k = runs.len() - 2; // runs[k] and runs[k + 1] are the top two
        let x = runs[k].length;
        let y = runs[k + 1].length;
        let reason;
        if k > 0 && runs[k - 1].length <= x + y {
            let w = runs[k - 1].length;
            reason = format!("Lengths {w}, {x}, {y}: {w} is not more than {x} + {y}");
            if w < y {
                k -= 1; // merge the middle run into the shorter of its neighbours
            }
        } else if k > 1 && runs[k - 2].length <= runs[k - 1].length + x {
            let v = runs[k - 2].length;
            let w = runs[k - 1].length;
            reason = format!("Lengths {v}, {w}, {x}: {v} is not more than {w} + {x}");
            if w < y {
                k -= 1;
            }
        } else if x <= y {
            reason = format!("Lengths {x}, {y}: {x} is not more than {y}");
        } else {
            break;
        }
        t.note(format!("{reason}. Merge the {} with the {}", run_name(k), run_name(k + 1)));
        merge_at(a, buffer, t, runs, k);
    }
}

/// Sort a. Stable: equal values keep their order. Runs shorter than min_run are extended to it.
/// CPython and Java choose min_run between 32 and 64 from the length of the array.
fn timsort(a: &mut TracedArray, t: &Tracer, min_run: i64) {
    let n = a.size() as i64;
    // Scratch space for merging, empty between merges.
    let mut buffer = t.array("buffer", vec![0; n as usize]);
    buffer.extent(0, n);
    let mut runs: Vec<Run> = Vec::new(); // the stack: runs[0] is at the bottom and starts at index 0, each run starts where the one below ends
    let mut lo = 0;
    if n > 0 {
        a.range("rest", 0, n - 1); // the part of the input that is not in a run yet
    }
    while lo < n {
        let mut length = count_run(a, t, lo);
        let depth = runs.len();
        a.range(&run_name(depth), lo, lo + length - 1);
        let forced = min_run.min(n - lo);
        if length < forced {
            t.note(format!("Only {length} in order: extend the run to {forced} values by insertion sort"));
            a.range(&run_name(depth), lo, lo + forced - 1);
            insertion_sort(a, lo, lo + forced - 1, lo + length);
            length = forced;
        }
        runs.push(Run { start: lo, length });
        lo += length;
        a.range("rest", lo, n - 1);
        t.set("run lengths", lengths(&runs));
        merge_collapse(a, &mut buffer, t, &mut runs);
    }
    if runs.len() > 1 {
        t.note("The input is used up: merge the runs that are left, from the top of the stack down");
    }
    while runs.len() > 1 {
        let mut k = runs.len() - 2;
        if k > 0 && runs[k - 1].length < runs[k + 1].length {
            k -= 1;
        }
        merge_at(a, &mut buffer, t, &mut runs, k);
    }
    if n > 0 {
        a.range(&run_name(0), 0, -1);
    }
    for i in 0..n {
        a.mark(i, "done");
    }
}

pub fn run(input: &Json, t: &Tracer) {
    let mut a = t.array("a", input["values"].as_i64_vec());
    timsort(&mut a, t, input["min_run"].as_i64());
}
