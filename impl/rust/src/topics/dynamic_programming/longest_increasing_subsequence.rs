//! Longest increasing subsequence, the quadratic way: extend the best run that ends earlier.

use algoviz::prelude::*;

/// Return the indices of a longest strictly increasing subsequence of a.
fn longest_increasing_subsequence(a: &TracedArray, t: &Tracer) -> Vec<usize> {
    let n = a.size();
    let mut length = t.array("length", vec![0; n]); // length[i]: the longest increasing run that ends at a[i]
    let mut previous: Vec<Option<usize>> = vec![None; n]; // the element before a[i] in that run, or none if a[i] starts it
    let mut longest = 0;
    let mut last = None;

    for i in 0..n {
        a.pointer("i", i);
        let mut best = 1; // a[i] on its own
        for j in 0..i {
            if a.less(j, i) {
                let candidate = length.get(j) + 1; // put a[i] after the best run ending at a[j]
                if candidate > best {
                    best = candidate;
                    previous[i] = Some(j);
                }
            }
        }
        length.set(i, best);
        if best > longest {
            longest = best;
            last = Some(i);
        }
    }
    t.set("longest", longest);

    // Walk back through the links from the end of the longest run.
    let mut indices = Vec::new();
    let mut k = last;
    while let Some(i) = k {
        a.mark(i, "path");
        indices.push(i);
        k = previous[i];
    }
    indices.reverse();
    indices
}

pub fn run(input: &Json, t: &Tracer) {
    let a = t.array("a", input["values"].as_i64_vec());
    longest_increasing_subsequence(&a, t);
}
