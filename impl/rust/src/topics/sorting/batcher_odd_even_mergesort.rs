//! Batcher's odd-even mergesort: a sorting network. Layer by layer it compares fixed pairs of positions,
//! whatever the values are, merging sorted runs of length 1, 2, 4, ... into runs twice as long.

use algoviz::prelude::*;

/// One comparator, for i < j: put the smaller of a[i] and a[j] first.
fn compare_exchange(a: &mut TracedArray, i: i64, j: i64) {
    if a.less(j, i) {
        a.swap(i, j);
    }
}

/// Sort a, whose length must be a power of two.
fn odd_even_mergesort(a: &mut TracedArray, t: &Tracer) {
    let n = a.size() as i64;
    let mut stages: i64 = 0; // log2(n)
    while (2 << stages) <= n {
        stages += 1;
    }
    t.set("comparators", ((stages * stages - stages + 4) << stages) / 4 - 1); // depends on n alone
    let mut width = 1;
    while width < n {
        // Merge neighbouring sorted runs of length `width` into sorted runs of length 2 * width.
        let mut gap = width;
        while gap >= 1 {
            // One layer: every comparator joins positions `gap` apart, and no two share a position,
            // so a circuit could do them all at once.
            if gap == width {
                t.note(format!(
                    "Merge runs of {width} into runs of {}: first compare each value with the one {gap} further on",
                    2 * width
                ));
            } else {
                t.note(format!(
                    "Next layer: compare values {gap} apart; the first and last {gap} of each run of {} sit it out",
                    2 * width
                ));
            }
            let mut block = -1;
            let mut start = gap % width;
            while start < n - gap {
                for i in 0..gap.min(n - start - gap) {
                    let lo = start + i;
                    let hi = start + i + gap;
                    if lo / (2 * width) == hi / (2 * width) {
                        // both inside the same pair of runs
                        if block != lo / (2 * width) {
                            block = lo / (2 * width);
                            a.range("merge", block * 2 * width, block * 2 * width + 2 * width - 1);
                        }
                        compare_exchange(a, lo, hi);
                    }
                }
                start += 2 * gap;
            }
            gap /= 2;
        }
        width *= 2;
    }
    if n > 1 {
        a.range("merge", 0, -1);
    }
    for i in 0..n {
        a.mark(i, "done");
    }
}

pub fn run(input: &Json, t: &Tracer) {
    let mut a = t.array("a", input["values"].as_i64_vec());
    odd_even_mergesort(&mut a, t);
}
