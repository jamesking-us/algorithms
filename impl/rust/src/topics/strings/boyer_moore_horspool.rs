//! Boyer-Moore-Horspool: compare from the pattern's right end, and let one text character say how far to slide.

use algoviz::prelude::*;

fn joined(positions: &[i64]) -> String {
    positions
        .iter()
        .map(|position| position.to_string())
        .collect::<Vec<_>>()
        .join(", ")
}

/// The characters of the pattern, each once, in order of first appearance.
fn distinct_characters(pattern: &TracedText) -> Vec<char> {
    let mut seen = Vec::new();
    for k in 0..pattern.size() {
        if !seen.contains(&pattern.peek(k)) {
            seen.push(pattern.peek(k));
        }
    }
    seen
}

/// The table column for a character: its own, or the last one if the pattern does not contain it.
fn column_of(alphabet: &[char], ch: char) -> usize {
    alphabet.iter().position(|&c| c == ch).unwrap_or(alphabet.len())
}

/// How far the pattern may slide when a given character of the text is under its last position.
///
/// A character that occurs in the pattern, not counting the pattern's last position, slides
/// the pattern until its rightmost such occurrence is under that text character. Any other
/// character lets the pattern slide past it: the whole length.
fn shift_table(pattern: &TracedText, alphabet: &[char], t: &Tracer) -> TracedGrid {
    let m = pattern.size() as i64;
    let mut labels: Vec<String> = alphabet.iter().map(|ch| ch.to_string()).collect();
    labels.push("other".to_string());
    let mut shift = t.table("shift", &["shift"], &labels);
    for column in 0..labels.len() {
        shift.set(0, column, m);
    }
    for k in 0..m - 1 {
        let ch = pattern.get(k);
        shift.set(0, column_of(alphabet, ch), m - 1 - k); // a later occurrence overwrites an earlier one
    }
    shift
}

/// Every position of the text at which the pattern occurs.
fn find_all(text: &TracedText, pattern: &TracedText, alphabet: &[char], shift: &TracedGrid, t: &Tracer) -> Vec<i64> {
    let n = text.size() as i64;
    let m = pattern.size() as i64;
    let mut found = Vec::new();
    let mut start: i64 = 0;
    while start + m <= n {
        pattern.align(text, start);
        let mut k = m - 1;
        while k >= 0 && text.equal(start + k, pattern, k) {
            k -= 1; // right to left
        }
        if k < 0 {
            found.push(start);
            for i in start..start + m {
                text.mark(i, "done");
            }
            t.set("matches", joined(&found));
        }
        let last = text.get(start + m - 1); // the text character under the pattern's last position
        start += shift.get(0, column_of(alphabet, last));
    }
    found
}

pub fn run(input: &Json, t: &Tracer) {
    let text = t.text("text", input["text"].as_str());
    let pattern = t.text("pattern", input["pattern"].as_str());
    let alphabet = distinct_characters(&pattern);
    let shift = shift_table(&pattern, &alphabet, t);
    let found = find_all(&text, &pattern, &alphabet, &shift, t);
    if found.is_empty() {
        t.note("The pattern does not occur in the text");
    }
}
