//! Median of medians: selection in linear time in the worst case, by choosing a pivot that cannot be bad.

use algoviz::prelude::*;

/// Sort a[lo..hi], at most five values.
fn insertion_sort(a: &mut TracedArray, lo: i64, hi: i64) {
    for i in lo + 1..=hi {
        let mut j = i;
        while j > lo && a.less(j, j - 1) {
            a.swap(j - 1, j);
            j -= 1;
        }
    }
}

/// Split a[lo..hi] three ways around the value at index pivot.
/// Returns (lt, gt): a[lo..lt-1] is smaller than the pivot, a[lt..gt] equals it, a[gt+1..hi] is larger.
fn partition(a: &mut TracedArray, lo: i64, hi: i64, pivot: i64) -> (i64, i64) {
    a.swap(pivot, hi); // park the pivot at the end while the others are split
    a.mark(hi, "pivot");
    // Throughout the loop:
    //   a[lo..lt-1] < pivot,  a[lt..i-1] == pivot,  a[i..gt] not examined yet,  a[gt+1..hi-1] > pivot.
    let mut lt = lo;
    let mut i = lo;
    let mut gt = hi - 1;
    while i <= gt {
        if a.less(i, hi) {
            a.swap(lt, i);
            lt += 1;
            i += 1;
        } else if a.less(hi, i) {
            a.swap(i, gt);
            gt -= 1;
        } else {
            i += 1;
        }
    }
    gt += 1;
    a.swap(gt, hi); // the pivot joins the values equal to it
    a.mark(hi, "idle");
    for j in lt..=gt {
        a.mark(j, "done");
    }
    (lt, gt)
}

/// Find a pivot for a[lo..hi] that is certain to be near the middle; return its index.
fn median_of_group_medians(a: &mut TracedArray, t: &Tracer, lo: i64, hi: i64) -> i64 {
    // Sort each group of five (the last may be shorter): its median is then its middle value.
    let mut start = lo;
    while start <= hi {
        let end = (start + 4).min(hi);
        a.range("group", start, end);
        insertion_sort(a, start, end);
        a.mark((start + end) / 2, "active");
        start += 5;
    }
    a.range("group", 0, -1);
    // Gather the medians at the front of the range.
    let mut count = 0;
    let mut start = lo;
    while start <= hi {
        let median = (start + (start + 4).min(hi)) / 2;
        a.mark(median, "idle");
        a.swap(lo + count, median);
        count += 1;
        start += 5;
    }
    a.range("row of medians", lo, lo + count - 1);
    // Their median is found by this same algorithm, on a fifth as many values.
    let middle = lo + (count - 1) / 2;
    select(a, t, lo, lo + count - 1, middle);
    if count > 5 {
        // that call partitioned: its marks are true of the medians, not of this range
        for i in lo..lo + count {
            a.mark(i, "idle");
        }
    }
    a.range("row of medians", 0, -1);
    middle
}

/// Rearrange a[lo..hi] so that a[k] holds the value that sorting the range would put there.
fn select(a: &mut TracedArray, t: &Tracer, lo: i64, hi: i64, k: i64) {
    t.enter("select", &[("lo", lo.into()), ("hi", hi.into()), ("k", k.into())]);
    a.range("search", lo, hi);
    if hi - lo < 5 {
        insertion_sort(a, lo, hi);
    } else {
        let pivot = median_of_group_medians(a, t, lo, hi);
        a.range("search", lo, hi);
        let (lt, gt) = partition(a, lo, hi, pivot);
        t.note(format!(
            "Pivot {}: {} of the {} values are smaller and {} are larger",
            a.peek(lt),
            lt - lo,
            hi - lo + 1,
            hi - gt
        ));
        if k < lt {
            select(a, t, lo, lt - 1, k);
        } else if k > gt {
            select(a, t, gt + 1, hi, k);
        }
    }
    t.exit();
}

/// Return the k-th smallest value, counting from k = 0 for the minimum.
/// Rearranges a so that the answer is at index k. Requires 0 <= k < a.size().
fn median_of_medians(a: &mut TracedArray, t: &Tracer, k: i64) -> i64 {
    t.set("k", k);
    a.pointer("k", k);
    let n = a.size() as i64;
    select(a, t, 0, n - 1, k);
    a.range("search", k, k);
    let answer = a.get(k);
    a.mark(k, "path");
    answer
}

pub fn run(input: &Json, t: &Tracer) {
    let mut a = t.array("a", input["values"].as_i64_vec());
    median_of_medians(&mut a, t, input["k"].as_i64());
}
