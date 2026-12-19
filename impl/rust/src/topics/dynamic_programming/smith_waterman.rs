//! Smith-Waterman: the best local alignment, the pair of stretches of two strings that line up best.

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

/// Find a stretch of a and a stretch of b that line up for the highest score. Return both,
/// padded with '-' at the gaps; both are empty if no column scores above zero.
///
/// A column of two equal characters scores `match` (positive), two different ones `mismatch`,
/// and a character against a gap scores `gap` (both negative).
fn smith_waterman(a: &[u8], b: &[u8], matched: i64, mismatch: i64, gap: i64, t: &Tracer) -> (String, String) {
    let n = a.len();
    let m = b.len();
    let mut score = t.table("score", &labels(a), &labels(b));
    for i in 0..=n {
        score.set(i, 0, 0); // an alignment may start anywhere, so nothing comes before it
    }
    for j in 1..=m {
        score.set(0, j, 0);
    }

    let mut best = 0;
    let mut best_i = 0;
    let mut best_j = 0;
    t.set("best", best); // an empty alignment scores zero
    for i in 1..=n {
        for j in 1..=m {
            let column = pair(a[i - 1], b[j - 1], matched, mismatch);
            let diagonal = score.get(i - 1, j - 1);
            let above = score.get(i - 1, j);
            let left = score.get(i, j - 1);
            let here = 0.max(diagonal + column).max(above + gap).max(left + gap); // 0: start afresh after this cell
            score.set(i, j, here);
            if here > best {
                if best > 0 {
                    score.mark(best_i, best_j, "idle");
                }
                best = here;
                best_i = i;
                best_j = j;
                score.mark(i, j, "target");
                t.set("best", best);
            }
        }
    }

    // Walk back from the best cell until the score falls to zero: that is where the alignment starts.
    let mut top = Vec::new();
    let mut bottom = Vec::new();
    let (mut i, mut j) = (best_i, best_j);
    while score.value(i, j) > 0 {
        score.mark(i, j, "path");
        let here = score.value(i, j);
        if here == score.value(i - 1, j - 1) + pair(a[i - 1], b[j - 1], matched, mismatch) {
            top.push(a[i - 1]);
            bottom.push(b[j - 1]);
            i -= 1;
            j -= 1;
        } else if here == score.value(i - 1, j) + gap {
            top.push(a[i - 1]);
            bottom.push(GAP);
            i -= 1;
        } else {
            top.push(GAP);
            bottom.push(b[j - 1]);
            j -= 1;
        }
    }
    top.reverse();
    bottom.reverse();
    let top = String::from_utf8_lossy(&top).into_owned();
    let bottom = String::from_utf8_lossy(&bottom).into_owned();

    // Show the alignment, one stretch above the other.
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
    smith_waterman(
        input["a"].as_str().as_bytes(),
        input["b"].as_str().as_bytes(),
        input["match"].as_i64(),
        input["mismatch"].as_i64(),
        input["gap"].as_i64(),
        t,
    );
}
