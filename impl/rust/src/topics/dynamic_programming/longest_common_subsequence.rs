//! Longest common subsequence: fill a table of answers for every pair of prefixes.

use algoviz::prelude::*;

/// One label per row or column: an empty one for the empty prefix, then each character.
fn labels(s: &[u8]) -> Vec<String> {
    let mut out = vec![String::new()];
    out.extend(s.iter().map(|&ch| (ch as char).to_string()));
    out
}

/// Return a longest string that is a subsequence of both a and b.
fn longest_common_subsequence(a: &[u8], b: &[u8], t: &Tracer) -> String {
    let n = a.len();
    let m = b.len();
    let mut dp = t.table("dp", &labels(a), &labels(b));
    for i in 0..=n {
        dp.set(i, 0, 0); // an empty prefix shares nothing
    }
    for j in 1..=m {
        dp.set(0, j, 0);
    }

    for i in 1..=n {
        for j in 1..=m {
            if a[i - 1] == b[j - 1] {
                let diagonal = dp.get(i - 1, j - 1);
                dp.set(i, j, diagonal + 1);
            } else {
                let above = dp.get(i - 1, j);
                let left = dp.get(i, j - 1);
                dp.set(i, j, above.max(left));
            }
        }
    }

    // Walk back from the corner to read off one answer.
    let mut result = Vec::new();
    let (mut i, mut j) = (n, m);
    while i > 0 && j > 0 {
        if a[i - 1] == b[j - 1] {
            dp.mark(i, j, "path");
            result.push(a[i - 1]);
            i -= 1;
            j -= 1;
        } else if dp.value(i - 1, j) >= dp.value(i, j - 1) {
            dp.mark(i, j, "visited");
            i -= 1;
        } else {
            dp.mark(i, j, "visited");
            j -= 1;
        }
    }
    result.reverse();
    let result = String::from_utf8_lossy(&result).into_owned();
    t.set("answer", result.as_str());
    result
}

pub fn run(input: &Json, t: &Tracer) {
    longest_common_subsequence(input["a"].as_str().as_bytes(), input["b"].as_str().as_bytes(), t);
}
