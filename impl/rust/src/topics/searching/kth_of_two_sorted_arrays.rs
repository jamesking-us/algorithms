//! The k-th smallest of two sorted arrays: compare the (k/2)-th candidates of each and discard up to k/2
//! values that cannot be the answer, until k is 1 or one array runs out.

use algoviz::prelude::*;

/// 1st, 2nd, 3rd, 4th, ..., 11th, 12th, 13th, ..., 21st.
fn ordinal(k: i64) -> String {
    if k % 100 == 11 || k % 100 == 12 || k % 100 == 13 {
        return format!("{k}th");
    }
    match k % 10 {
        1 => format!("{k}st"),
        2 => format!("{k}nd"),
        3 => format!("{k}rd"),
        _ => format!("{k}th"),
    }
}

/// Return the k-th smallest value (k from 1) of the sorted arrays a and b together.
fn kth_smallest(a: &TracedArray, b: &TracedArray, t: &Tracer, mut k: i64) -> i64 {
    let mut i: i64 = 0; // a[..i-1] and b[..j-1] are discarded: all of them are among the k-1 smallest
    let mut j: i64 = 0;
    let a_size = a.size() as i64;
    let b_size = b.size() as i64;
    t.set("k", k);
    a.range("candidates", i, a_size - 1);
    b.range("candidates", j, b_size - 1);
    loop {
        if i == a_size {
            t.note(format!("a is used up: the answer is the {} value left in b", ordinal(k)));
            b.mark(j + k - 1, "path");
            return b.get(j + k - 1);
        }
        if j == b_size {
            t.note(format!("b is used up: the answer is the {} value left in a", ordinal(k)));
            a.mark(i + k - 1, "path");
            return a.get(i + k - 1);
        }
        if k == 1 {
            let x = a.get(i);
            let y = b.get(j);
            t.note("k is 1: the answer is the smaller of the two front values");
            if x <= y {
                a.mark(i, "path");
                return x;
            }
            b.mark(j, "path");
            return y;
        }
        let half = k / 2;
        // Look k/2 values into each array, or at its last value if it is shorter.
        let p = (i + half).min(a_size) - 1;
        let q = (j + half).min(b_size) - 1;
        a.pointer("probe", p);
        b.pointer("probe", q);
        let x = a.get(p);
        let y = b.get(q);
        if x <= y {
            // Only a[i..p-1] and values in b[j..q-1] can come before a[p]: at most k - 2 of them, so a[p]
            // and everything before it are among the k - 1 smallest and none of them is the k-th.
            t.note(format!("{x} <= {y}: a[{i}..{p}] are all among the smallest {}; discard them", k - 1));
            for s in i..=p {
                a.mark(s, "rejected");
            }
            k -= p - i + 1;
            i = p + 1;
            a.range("candidates", i, a_size - 1);
        } else {
            t.note(format!("{y} < {x}: b[{j}..{q}] are all among the smallest {}; discard them", k - 1));
            for s in j..=q {
                b.mark(s, "rejected");
            }
            k -= q - j + 1;
            j = q + 1;
            b.range("candidates", j, b_size - 1);
        }
        t.set("k", k);
        a.pointer("probe", -1);
        b.pointer("probe", -1);
    }
}

pub fn run(input: &Json, t: &Tracer) {
    let a = t.array("a", input["a"].as_i64_vec());
    let b = t.array("b", input["b"].as_i64_vec());
    kth_smallest(&a, &b, t, input["k"].as_i64());
}
