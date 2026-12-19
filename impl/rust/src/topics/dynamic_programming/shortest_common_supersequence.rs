//! Shortest common supersequence: the shortest string that contains two strings as subsequences.

use algoviz::prelude::*;

/// One label per row or column: each character, then an empty one for the empty suffix.
fn labels(s: &[u8]) -> Vec<String> {
    let mut out: Vec<String> = s.iter().map(|&ch| (ch as char).to_string()).collect();
    out.push(String::new());
    out
}

/// Return a shortest string that has both a and b as subsequences.
///
/// Characters the two share in a longest common subsequence are written once; every other
/// character is written on its own. So the answer is len(a) + len(b) - LCS characters long.
fn shortest_common_supersequence(a: &str, b: &str, t: &Tracer) -> String {
    let (ab, bb) = (a.as_bytes(), b.as_bytes());
    let n = ab.len();
    let m = bb.len();
    // lcs[i][j]: the longest common subsequence of the suffixes a[i:] and b[j:]. The last row and
    // column stand for an empty suffix.
    let mut lcs = t.table("lcs", &labels(ab), &labels(bb));
    for i in 0..=n {
        lcs.set(i, m, 0);
    }
    for j in 0..m {
        lcs.set(n, j, 0);
    }
    for i in (0..n).rev() {
        for j in (0..m).rev() {
            if ab[i] == bb[j] {
                let diagonal = lcs.get(i + 1, j + 1);
                lcs.set(i, j, diagonal + 1);
            } else {
                let below = lcs.get(i + 1, j);
                let right = lcs.get(i, j + 1);
                lcs.set(i, j, below.max(right));
            }
        }
    }
    t.set("lcs", lcs.value(0, 0));

    // Walk forward from the top-left corner, writing the supersequence as we go.
    let first = t.text("a", a);
    let second = t.text("b", b);
    let mut out = t.text("result", "");
    let mut i = 0;
    let mut j = 0;
    while i < n || j < m {
        lcs.mark(i, j, "path");
        if i < n && j < m && ab[i] == bb[j] {
            out.append(&a[i..i + 1]); // a shared character, written once for both
            out.mark(out.size() - 1, "path");
            first.mark(i, "path");
            second.mark(j, "path");
            i += 1;
            j += 1;
        } else if j == m || (i < n && lcs.value(i + 1, j) >= lcs.value(i, j + 1)) {
            out.append(&a[i..i + 1]); // a[i] is not in the common part that is left: write it alone
            first.mark(i, "visited");
            i += 1;
        } else {
            out.append(&b[j..j + 1]);
            second.mark(j, "visited");
            j += 1;
        }
    }
    lcs.mark(n, m, "path");
    t.set("length", out.size());
    out.as_str().to_string()
}

pub fn run(input: &Json, t: &Tracer) {
    shortest_common_supersequence(input["a"].as_str(), input["b"].as_str(), t);
}
