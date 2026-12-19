//! Boyer-Moore: compare from the pattern's right end, then slide by the larger of two rules, bad character and good suffix.

use algoviz::prelude::*;

const SUFFIX: usize = 0; // the rows of the good-suffix table: one column for each position of the pattern
const SHIFT: usize = 1;

fn joined(positions: &[i64]) -> String {
    positions.iter().map(|p| p.to_string()).collect::<Vec<_>>().join(", ")
}

/// The characters of the pattern, each once, in order of first appearance.
fn distinct_characters(pattern: &TracedText) -> String {
    let mut seen = String::new();
    for k in 0..pattern.size() {
        if !seen.contains(pattern.peek(k)) {
            seen.push(pattern.peek(k));
        }
    }
    seen
}

/// The table column for a character: its own, or the last one if the pattern does not contain it.
fn column_of(alphabet: &str, ch: char) -> usize {
    alphabet.find(ch).unwrap_or(alphabet.len())
}

/// Where each character occurs last in the pattern; -1 for a character it does not contain.
fn bad_character_table(pattern: &TracedText, alphabet: &str, t: &Tracer) -> TracedGrid {
    let mut labels: Vec<String> = alphabet.chars().map(|ch| ch.to_string()).collect();
    labels.push("other".to_string());
    let mut last = t.table("last", &["last"], &labels);
    last.set(0, alphabet.len(), -1);
    for k in 0..pattern.size() {
        let ch = pattern.get(k);
        last.set(0, column_of(alphabet, ch), k); // a later occurrence overwrites an earlier one
    }
    last
}

/// How far the pattern may slide when the comparison fails at position j, after the part right of j matched.
///
/// Row `suffix` holds, for each position i, the length of the longest stretch ending at i
/// that is also a suffix of the pattern. Row `shift` is worked out from it.
fn good_suffix_table(pattern: &TracedText, t: &Tracer) -> TracedGrid {
    let m = pattern.size() as i64;
    let labels: Vec<String> = pattern.as_str().chars().map(|ch| ch.to_string()).collect();
    let mut table = t.table("good suffix", &["suffix", "shift"], &labels);
    table.set(SUFFIX, m - 1, m);
    for i in (0..m - 1).rev() {
        let mut length = 0; // compared directly; it can be done in linear time, as for the Z algorithm
        while length <= i && pattern.equal(i - length, pattern, m - 1 - length) {
            length += 1;
        }
        table.set(SUFFIX, i, length);
    }

    // No other copy of the matched part: slide until the longest prefix of the pattern that is
    // also a suffix of it (a border) lines up with the end of the matched part, or past it all.
    let mut j = 0;
    for border in (0..m).rev() {
        if border == 0 || table.get(SUFFIX, border - 1) == border {
            while j < m - border {
                // the matched part, m - 1 - j characters, is at least as long as the border
                table.set(SHIFT, j, m - border);
                j += 1;
            }
        }
    }

    // Another copy of the matched suffix ends at i: slide it under the text that matched.
    // Copies nearer the end come later and give smaller shifts, so they win.
    for i in 0..m - 1 {
        let length = table.get(SUFFIX, i);
        table.set(SHIFT, m - 1 - length, m - 1 - i);
    }
    table
}

/// Every position of the text at which the pattern occurs.
fn find_all(
    text: &TracedText,
    pattern: &TracedText,
    alphabet: &str,
    last: &TracedGrid,
    good: &TracedGrid,
    t: &Tracer,
) -> Vec<i64> {
    let n = text.size() as i64;
    let m = pattern.size() as i64;
    let mut found = Vec::new();
    let mut start = 0;
    while start + m <= n {
        pattern.align(text, start);
        let mut j = m - 1;
        while j >= 0 && text.equal(start + j, pattern, j) {
            j -= 1; // right to left
        }
        if j < 0 {
            found.push(start);
            for i in start..start + m {
                text.mark(i, "done");
            }
            t.set("matches", joined(&found));
            start += good.get(SHIFT, 0);
            continue;
        }
        // The text character that failed: line it up with its last occurrence in the pattern.
        let ch = text.get(start + j);
        let bad_shift = j - last.get(0, column_of(alphabet, ch)); // zero or negative if that occurrence is to the right
        let good_shift = good.get(SHIFT, j);
        t.set("bad character", bad_shift);
        t.set("good suffix", good_shift);
        start += bad_shift.max(good_shift);
    }
    found
}

pub fn run(input: &Json, t: &Tracer) {
    let text = t.text("text", input["text"].as_str());
    let pattern = t.text("pattern", input["pattern"].as_str());
    let alphabet = distinct_characters(&pattern);
    let last = bad_character_table(&pattern, &alphabet, t);
    let good = good_suffix_table(&pattern, t);
    let found = find_all(&text, &pattern, &alphabet, &last, &good, t);
    if found.is_empty() {
        t.note("The pattern does not occur in the text");
    }
}
