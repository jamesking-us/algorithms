//! Longest common substring: the longest run of characters that appears, unbroken, in both strings.

use algoviz::prelude::*;

/// One label per row or column: an empty one for the empty prefix, then each character.
fn labels(s: &[u8]) -> Vec<String> {
    let mut out = vec![String::new()];
    out.extend(s.iter().map(|&ch| (ch as char).to_string()));
    out
}

/// Return a longest string that is a substring of both a and b; the first found if several tie.
fn longest_common_substring(a: &str, b: &str, t: &Tracer) -> String {
    let (ab, bb) = (a.as_bytes(), b.as_bytes());
    let n = ab.len();
    let m = bb.len();
    let mut dp = t.table("dp", &labels(ab), &labels(bb)); // dp[i][j]: the longest common run ending at a[i-1] and b[j-1]
    for i in 0..=n {
        dp.set(i, 0, 0); // an empty prefix ends no run
    }
    for j in 1..=m {
        dp.set(0, j, 0);
    }

    let mut best = 0;
    let mut best_i = 0;
    let mut best_j = 0;
    for i in 1..=n {
        for j in 1..=m {
            if ab[i - 1] == bb[j - 1] {
                let diagonal = dp.get(i - 1, j - 1);
                dp.set(i, j, diagonal + 1); // the run ending one step back grows by this character
                if diagonal + 1 > best {
                    if best > 0 {
                        dp.mark(best_i, best_j, "idle");
                    }
                    best = diagonal + 1;
                    best_i = i;
                    best_j = j;
                    dp.mark(i, j, "target");
                    t.set("longest", best);
                }
            } else {
                dp.set(i, j, 0); // a mismatch breaks every run here
            }
        }
    }

    if best == 0 {
        t.note("The strings share no character, so the longest common substring is empty");
    }
    // The run is the diagonal that ends at the best cell.
    let best = best as usize;
    for k in 0..best {
        dp.mark(best_i - k, best_j - k, "path");
    }
    let answer = a[best_i - best..best_i].to_string();
    t.set("answer", answer.as_str());
    answer
}

pub fn run(input: &Json, t: &Tracer) {
    longest_common_substring(input["a"].as_str(), input["b"].as_str(), t);
}
