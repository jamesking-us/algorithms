//! Introsort: quicksort that counts how deep it has gone and hands a range to heapsort when that is too deep.

use algoviz::prelude::*;

const SMALL: i64 = 5; // a range shorter than this is finished by insertion sort; libraries use 16 to 32

/// The largest k with 2^k <= n, and 0 when n is 0.
fn floor_log2(mut n: i64) -> i64 {
    let mut k = 0;
    while n > 1 {
        n /= 2;
        k += 1;
    }
    k
}

/// Let the heap's value i sink until neither child is larger. The heap is a[lo..lo+n-1], with its root at lo.
fn sift_down(a: &mut TracedArray, lo: i64, mut i: i64, n: i64) {
    while 2 * i + 1 < n {
        let mut child = 2 * i + 1;
        if child + 1 < n && a.less(lo + child, lo + child + 1) {
            child += 1; // the larger of the two children
        }
        if !a.less(lo + i, lo + child) {
            break;
        }
        a.swap(lo + i, lo + child);
        i = child;
    }
}

/// Sort a[lo..hi] in O(n log n) whatever its order: build a max-heap there, then move its largest to the end.
fn heapsort(a: &mut TracedArray, lo: i64, hi: i64) {
    let n = hi - lo + 1;
    a.range("heap", lo, hi);
    for i in (0..n / 2).rev() {
        sift_down(a, lo, i, n);
    }
    for end in (1..n).rev() {
        a.swap(lo, lo + end);
        a.mark(lo + end, "done");
        a.range("heap", lo, lo + end - 1);
        sift_down(a, lo, 0, end);
    }
    a.range("heap", 0, -1);
    a.mark(lo, "done");
}

/// Sort a[lo..hi]: let each value in turn sink leftwards past the larger ones before it.
fn insertion_sort(a: &mut TracedArray, lo: i64, hi: i64) {
    for i in lo + 1..=hi {
        let mut j = i;
        while j > lo && a.less(j, j - 1) {
            a.swap(j - 1, j);
            j -= 1;
        }
    }
    for i in lo..=hi {
        a.mark(i, "done");
    }
}

/// Partition a[lo..hi] around the median of its first, middle and last values; return the pivot's index.
fn partition(a: &mut TracedArray, lo: i64, hi: i64) -> i64 {
    let mid = lo + (hi - lo) / 2;
    // Put the three samples in order. Then a[lo] and a[hi] are already on the correct sides of the pivot, a[mid].
    if a.less(mid, lo) {
        a.swap(lo, mid);
    }
    if a.less(hi, lo) {
        a.swap(lo, hi);
    }
    if a.less(hi, mid) {
        a.swap(mid, hi);
    }
    a.swap(mid, hi - 1); // park the pivot beside the last value while the rest is partitioned
    a.mark(hi - 1, "pivot");
    let mut i = lo + 1;
    for j in lo + 1..hi - 1 {
        if a.less(j, hi - 1) {
            a.swap(i, j);
            i += 1;
        }
    }
    a.mark(hi - 1, "idle");
    a.swap(i, hi - 1);
    a.mark(i, "done");
    i
}

fn sort(a: &mut TracedArray, t: &Tracer, lo: i64, hi: i64, depth: i64, limit: i64) {
    t.enter("sort", &[("lo", lo.into()), ("hi", hi.into()), ("depth", depth.into())]);
    a.range("subarray", lo, hi);
    if hi - lo + 1 < SMALL {
        insertion_sort(a, lo, hi);
    } else if depth == limit {
        t.note(format!(
            "Depth {depth} is the limit: quicksort stops here and heapsort finishes positions {lo} to {hi}"
        ));
        heapsort(a, lo, hi);
    } else {
        let p = partition(a, lo, hi);
        sort(a, t, lo, p - 1, depth + 1, limit);
        sort(a, t, p + 1, hi, depth + 1, limit);
    }
    t.exit();
}

fn introsort(a: &mut TracedArray, t: &Tracer) {
    let n = a.size() as i64;
    let limit = 2 * floor_log2(n); // balanced quicksort needs about log2(n) levels; twice that means it is going badly
    t.set("depth limit", limit);
    sort(a, t, 0, n - 1, 0, limit);
    a.range("subarray", 0, -1);
}

pub fn run(input: &Json, t: &Tracer) {
    let mut a = t.array("a", input["values"].as_i64_vec());
    introsort(&mut a, t);
}
