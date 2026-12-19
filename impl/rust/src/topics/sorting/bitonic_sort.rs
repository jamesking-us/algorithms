//! Bitonic sort: a sorting network. It compares the same pairs of positions in the same order whatever the values are.

use algoviz::prelude::*;

/// One comparator, for i < j: put the smaller of a[i] and a[j] first if rising, the larger first if not.
fn compare_exchange(a: &mut TracedArray, i: i64, j: i64, rising: bool) {
    if rising {
        if a.less(j, i) {
            a.swap(i, j);
        }
    } else if a.less(i, j) {
        a.swap(i, j);
    }
}

/// Sort a[lo..lo+size-1], which rises and then falls (or falls and then rises), into the given order.
fn bitonic_merge(a: &mut TracedArray, lo: i64, size: i64, rising: bool) {
    a.range("bitonic sequence", lo, lo + size - 1);
    let mut half = size / 2;
    while half >= 1 {
        // Compare each value with the one `half` further on. Afterwards each stretch of `half` values is
        // bitonic again, and no value is on the wrong side of the boundary between two stretches.
        let mut start = lo;
        while start < lo + size {
            for i in start..start + half {
                compare_exchange(a, i, i + half, rising);
            }
            start += 2 * half;
        }
        half /= 2;
    }
}

/// Sort a, whose length must be a power of two.
fn bitonic_sort(a: &mut TracedArray, t: &Tracer) {
    let n = a.size() as i64;
    let mut stages = 0; // log2(n)
    while (2 << stages) <= n {
        stages += 1;
    }
    t.set("comparators", n * stages * (stages + 1) / 4); // the size of the network: it depends on n alone
    let mut size = 2;
    for stage in 1..=stages {
        if size < n {
            t.note(format!(
                "Stage {stage}: merge bitonic sequences of length {size}, into rising and falling order in turn"
            ));
        } else {
            t.note(format!("Stage {stage}: merge the bitonic sequence of length {size} into rising order"));
        }
        let mut lo = 0;
        while lo < n {
            // Neighbouring blocks are sorted in opposite directions, so that together they rise and
            // then fall: a bitonic sequence for the next stage. The last stage has one block, rising.
            bitonic_merge(a, lo, size, lo / size % 2 == 0);
            lo += size;
        }
        size *= 2;
    }
    if n > 1 {
        a.range("bitonic sequence", 0, -1);
    }
    for i in 0..n {
        a.mark(i, "done");
    }
}

pub fn run(input: &Json, t: &Tracer) {
    let mut a = t.array("a", input["values"].as_i64_vec());
    bitonic_sort(&mut a, t);
}
