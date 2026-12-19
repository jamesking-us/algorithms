//! Bucket sort: scatter the values into buckets that each cover part of the range, then sort each bucket.

use algoviz::prelude::*;

/// Sort a[lo..hi]: let each value in turn sink leftwards past the larger ones before it.
fn insertion_sort(a: &mut TracedArray, lo: i64, hi: i64) {
    for i in lo + 1..=hi {
        let mut j = i;
        while j > lo && a.less(j, j - 1) {
            a.swap(j, j - 1);
            j -= 1;
        }
    }
}

/// Sort a, whose values must all be integers in 0..limit-1, using `count` buckets of equal width.
fn bucket_sort(a: &mut TracedArray, t: &Tracer, count: i64, limit: i64) {
    let n = a.size() as i64;
    let mut buckets = t.buckets("buckets", count);

    t.note("Scatter: each value goes into the bucket that covers its part of the range");
    for i in 0..n {
        let v = a.get(i);
        let b = v * count / limit;
        t.set("bucket", format!("floor({v} * {count} / {limit}) = {b}"));
        buckets.put(b, v);
    }

    t.note("Gather: empty the buckets in order into the array, and sort each one's stretch by insertion");
    let mut start = 0; // where the current bucket's values begin in the array
    for b in 0..count {
        let size = buckets.size(b) as i64;
        if size == 0 {
            continue;
        }
        let end = start + size - 1;
        a.range("bucket", start, end);
        for i in start..=end {
            let v = buckets.peek_key(b, 0);
            buckets.remove(b, 0);
            a.set(i, v);
        }
        insertion_sort(a, start, end);
        for i in start..=end {
            a.mark(i, "done");
        }
        start = end + 1;
    }
    if n > 0 {
        a.range("bucket", 0, -1);
    }
}

pub fn run(input: &Json, t: &Tracer) {
    let mut a = t.array("a", input["values"].as_i64_vec());
    bucket_sort(&mut a, t, input["buckets"].as_i64(), input["limit"].as_i64());
}
