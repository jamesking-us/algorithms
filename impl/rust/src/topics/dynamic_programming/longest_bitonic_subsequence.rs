//! Longest bitonic subsequence: the longest run that rises and then falls, from two passes of LIS.

use algoviz::prelude::*;

/// Return the indices of a longest subsequence of a that strictly increases and then strictly decreases.
fn longest_bitonic_subsequence(a: &TracedArray, t: &Tracer) -> Vec<usize> {
    let n = a.size();
    let mut rising = t.array("rising", vec![0; n]); // rising[i]: the longest increasing run that ends at a[i]
    let mut falling = t.array("falling", vec![0; n]); // falling[i]: the longest decreasing run that starts at a[i]
    let mut before: Vec<Option<usize>> = vec![None; n]; // the element before a[i] in its rising run, or none
    let mut after: Vec<Option<usize>> = vec![None; n]; // the element after a[i] in its falling run, or none

    // From the left: the longest increasing subsequence ending at each element.
    for i in 0..n {
        a.pointer("i", i);
        let mut best = 1;
        for j in 0..i {
            if a.less(j, i) {
                let candidate = rising.get(j) + 1;
                if candidate > best {
                    best = candidate;
                    before[i] = Some(j);
                }
            }
        }
        rising.set(i, best);
    }

    // From the right: the longest decreasing subsequence starting at each element.
    for i in (0..n).rev() {
        a.pointer("i", i);
        let mut best = 1;
        for j in i + 1..n {
            if a.less(j, i) {
                let candidate = falling.get(j) + 1;
                if candidate > best {
                    best = candidate;
                    after[i] = Some(j);
                }
            }
        }
        falling.set(i, best);
    }
    a.pointer("i", -1);

    // Join them at every possible peak; the peak is counted in both, so subtract one.
    let mut total = t.array("bitonic", vec![0; n]);
    let mut peak = 0;
    for i in 0..n {
        let up = rising.get(i);
        let down = falling.get(i);
        total.set(i, up + down - 1);
        if total.peek(i) > total.peek(peak) {
            peak = i;
        }
    }
    total.mark(peak, "done");
    a.mark(peak, "pivot");
    t.set("longest", total.peek(peak));

    // Walk back down the rising side and forward down the falling side.
    let mut indices = Vec::new();
    let mut k = before[peak];
    while let Some(i) = k {
        a.mark(i, "path");
        indices.push(i);
        k = before[i];
    }
    indices.reverse();
    indices.push(peak);
    k = after[peak];
    while let Some(i) = k {
        a.mark(i, "path");
        indices.push(i);
        k = after[i];
    }
    indices
}

pub fn run(input: &Json, t: &Tracer) {
    let a = t.array("a", input["values"].as_i64_vec());
    longest_bitonic_subsequence(&a, t);
}
