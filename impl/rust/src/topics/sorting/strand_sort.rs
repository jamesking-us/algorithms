//! Strand sort: pull an increasing strand out of the input, merge it into the output, and repeat.

use algoviz::prelude::*;

/// Move an increasing strand out of a[0..remaining-1] into `strand`: the first value, then every
/// value at least as large as the last one taken. The rest close up at the front. Returns its length.
fn pull_strand(a: &mut TracedArray, strand: &mut TracedArray, remaining: i64) -> i64 {
    a.pointer("read", 0);
    let first = a.get(0);
    strand.set(0, first);
    let mut length = 1;
    let mut last = first;
    let mut keep = 0; // values that stay are packed into a[0..keep-1]
    for i in 1..remaining {
        a.pointer("read", i);
        let value = a.get(i);
        if value >= last {
            strand.set(length, value);
            length += 1;
            last = value;
        } else {
            if keep != i {
                a.set(keep, value);
            }
            keep += 1;
        }
    }
    a.pointer("read", -1);
    a.range("unsorted", 0, keep - 1);
    length
}

/// Merge the strand with the sorted a[sorted_from..n-1] into a[sorted_from-length..n-1], front to back.
/// The slots just before the sorted part are free: exactly `length` values left the unsorted part.
fn merge(a: &mut TracedArray, strand: &mut TracedArray, length: i64, sorted_from: i64) {
    let n = a.size() as i64;
    let mut k = sorted_from - length; // next slot to fill
    let mut i = sorted_from; // next sorted value
    let mut j = 0; // next strand value
    a.range("sorted", k, n - 1);
    while j < length {
        // once the strand is used up, the rest of the sorted part is already in place
        let mut take = strand.get(j);
        if i < n {
            let here = a.get(i);
            if here <= take {
                take = here;
                i += 1;
            } else {
                j += 1;
            }
        } else {
            j += 1;
        }
        a.set(k, take);
        k += 1;
    }
    strand.extent(0, strand.size());
}

/// Sort a. Values not yet pulled stay packed at the front of a; the sorted output grows at its back.
fn strand_sort(a: &mut TracedArray, t: &Tracer) {
    let n = a.size() as i64;
    let mut strand = t.array("strand", vec![0; n as usize]);
    strand.extent(0, n);
    let mut remaining = n; // a[0..remaining-1] is still unsorted
    let mut sorted_from = n; // a[sorted_from..n-1] is sorted
    let mut strands = 0;
    t.note("Pull an increasing strand out of the unsorted front of a, then merge it into the sorted back");
    while remaining > 0 {
        strands += 1;
        t.set("strands", strands);
        let length = pull_strand(a, &mut strand, remaining);
        remaining -= length;
        merge(a, &mut strand, length, sorted_from);
        sorted_from -= length;
    }
    for i in 0..n {
        a.mark(i, "done");
    }
    a.range("sorted", 0, -1);
}

pub fn run(input: &Json, t: &Tracer) {
    let mut a = t.array("a", input["values"].as_i64_vec());
    strand_sort(&mut a, t);
}
