//! Needleman-Wunsch: the best global alignment of two strings under match, mismatch and gap scores.

use algoviz::prelude::*;

const GAP: u8 = b'-';

/// One label per row or column: an empty one for the empty prefix, then each character.
fn labels(s: &[u8]) -> Vec<String> {
    let mut out = vec![String::new()];
    out.extend(s.iter().map(|&ch| (ch as char).to_string()));
    out
}

/// The score of a column that holds the characters x and y.
fn pair(x: u8, y: u8, matched: i64, mismatch: i64) -> i64 {
    if x == y { matched } else { mismatch }
}

/// Line up all of a with all of b for the highest score. Return both, padded with '-' at the gaps.
///
/// A column of two equal characters scores `match`, two different ones `mismatch`, and a
/// character against a gap scores `gap` (usually negative).
fn needleman_wunsch(a: &[u8], b: &[u8], matched: i64, mismatch: i64, gap: i64, t: &Tracer) -> (String, String) {
    let n = a.len();
    let m = b.len();
    let mut score = t.table("score", &labels(a), &labels(b));
    for i in 0..=n {
        score.set(i, 0, i as i64 * gap); // the first i characters of a, all against gaps
    }
    for j in 1..=m {
        score.set(0, j, j as i64 * gap);
    }

    for i in 1..=n {
        for j in 1..=m {
            let column = pair(a[i - 1], b[j - 1], matched, mismatch);
            let diagonal = score.get(i - 1, j - 1); // a[i - 1] against b[j - 1]
            let above = score.get(i - 1, j); // a[i - 1] against a gap
            let left = score.get(i, j - 1); // b[j - 1] against a gap
            score.set(i, j, (diagonal + column).max(above + gap).max(left + gap));
        }
    }
    t.set("score", score.value(n, m));

    // Walk back from the corner, each time to a neighbour the score came from.
    let mut top = Vec::new();
    let mut bottom = Vec::new();
    let (mut i, mut j) = (n, m);
    score.mark(i, j, "path");
    while i > 0 || j > 0 {
        let here = score.value(i, j);
        if i > 0 && j > 0 && here == score.value(i - 1, j - 1) + pair(a[i - 1], b[j - 1], matched, mismatch) {
            top.push(a[i - 1]);
            bottom.push(b[j - 1]);
            i -= 1;
            j -= 1;
        } else if i > 0 && here == score.value(i - 1, j) + gap {
            top.push(a[i - 1]);
            bottom.push(GAP);
            i -= 1;
        } else {
            top.push(GAP);
            bottom.push(b[j - 1]);
            j -= 1;
        }
        score.mark(i, j, "path");
    }
    top.reverse();
    bottom.reverse();
    let top = String::from_utf8_lossy(&top).into_owned();
    let bottom = String::from_utf8_lossy(&bottom).into_owned();

    // Show the alignment, one string above the other.
    let upper = t.text("aligned a", top.as_str());
    let lower = t.text("aligned b", bottom.as_str());
    lower.align(&upper, 0);
    let (tb, bb) = (top.as_bytes(), bottom.as_bytes());
    for k in 0..tb.len() {
        if tb[k] == bb[k] {
            upper.mark(k, "done");
            lower.mark(k, "done");
        } else if tb[k] != GAP && bb[k] != GAP {
            upper.mark(k, "rejected");
            lower.mark(k, "rejected");
        }
    }
    (top, bottom)
}

pub fn run(input: &Json, t: &Tracer) {
    t.legend("done", "Match");
    t.legend("rejected", "Mismatch");
    needleman_wunsch(
        input["a"].as_str().as_bytes(),
        input["b"].as_str().as_bytes(),
        input["match"].as_i64(),
        input["mismatch"].as_i64(),
        input["gap"].as_i64(),
        t,
    );
}
