//! Edit distance (Levenshtein): the fewest single-character edits that turn one string into another.

use algoviz::prelude::*;

const GAP: u8 = b'-';

/// One label per row or column: an empty one for the empty prefix, then each character.
fn labels(s: &[u8]) -> Vec<String> {
    let mut out = vec![String::new()];
    out.extend(s.iter().map(|&ch| (ch as char).to_string()));
    out
}

/// Line a up with b using the fewest edits. Return both strings, padded with '-' at the gaps.
///
/// A column holding two equal characters is a match and costs nothing. Two different
/// characters are a replacement, a gap under a character is a deletion, and a gap above a
/// character is an insertion.
fn edit_distance(a: &[u8], b: &[u8], t: &Tracer) -> (String, String) {
    let n = a.len();
    let m = b.len();
    let mut dp = t.table("dp", &labels(a), &labels(b));
    for i in 0..=n {
        dp.set(i, 0, i); // delete all i characters
    }
    for j in 1..=m {
        dp.set(0, j, j); // insert all j characters
    }

    for i in 1..=n {
        for j in 1..=m {
            if a[i - 1] == b[j - 1] {
                let diagonal = dp.get(i - 1, j - 1);
                dp.set(i, j, diagonal); // the characters match: no edit
            } else {
                let diagonal = dp.get(i - 1, j - 1); // replace
                let above = dp.get(i - 1, j); // delete
                let left = dp.get(i, j - 1); // insert
                dp.set(i, j, 1 + diagonal.min(above).min(left));
            }
        }
    }
    t.set("distance", dp.value(n, m));

    // Walk back from the corner. Each step that costs an edit is on the path.
    let mut top = Vec::new();
    let mut bottom = Vec::new();
    let (mut i, mut j) = (n, m);
    while i > 0 || j > 0 {
        if i > 0 && j > 0 && a[i - 1] == b[j - 1] {
            dp.mark(i, j, "visited"); // match: keep the character
            top.push(a[i - 1]);
            bottom.push(b[j - 1]);
            i -= 1;
            j -= 1;
        } else if i > 0 && j > 0 && dp.value(i, j) == dp.value(i - 1, j - 1) + 1 {
            dp.mark(i, j, "path"); // replace a[i - 1] with b[j - 1]
            top.push(a[i - 1]);
            bottom.push(b[j - 1]);
            i -= 1;
            j -= 1;
        } else if i > 0 && dp.value(i, j) == dp.value(i - 1, j) + 1 {
            dp.mark(i, j, "path"); // delete a[i - 1]
            top.push(a[i - 1]);
            bottom.push(GAP);
            i -= 1;
        } else {
            dp.mark(i, j, "path"); // insert b[j - 1]
            top.push(GAP);
            bottom.push(b[j - 1]);
            j -= 1;
        }
    }
    top.reverse();
    bottom.reverse();
    (String::from_utf8_lossy(&top).into_owned(), String::from_utf8_lossy(&bottom).into_owned())
}

pub fn run(input: &Json, t: &Tracer) {
    edit_distance(input["a"].as_str().as_bytes(), input["b"].as_str().as_bytes(), t);
}
