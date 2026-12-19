//! Knuth-Morris-Pratt: find a pattern without ever moving backwards in the text.

use algoviz::prelude::*;

fn joined(positions: &[i64]) -> String {
    positions
        .iter()
        .map(|position| position.to_string())
        .collect::<Vec<_>>()
        .join(", ")
}

/// One column label per character.
fn characters(s: &str) -> Vec<String> {
    s.chars().map(|ch| ch.to_string()).collect()
}

/// For every prefix of the pattern, the length of its longest border.
///
/// A border of a string is a proper prefix of it that is also a suffix of it: ABAB has the
/// border AB. Entry k of the table is about the prefix that ends at pattern[k].
fn failure_function(pattern: &TracedText, t: &Tracer) -> TracedGrid {
    let m = pattern.size() as i64;
    let mut failure = t.table("failure", &["border"], &characters(pattern.as_str()));
    failure.set(0, 0, 0); // one character has no proper prefix
    let mut length: i64 = 0; // the border of pattern[0..k-1] that pattern[k] may extend
    let mut k: i64 = 1;
    while k < m {
        if pattern.equal(k, pattern, length) {
            length += 1;
            failure.set(0, k, length);
            k += 1;
            pattern.range("prefix", 0, length - 1);
            pattern.range("suffix", k - length, k - 1);
        } else if length > 0 {
            length = failure.get(0, length - 1); // try the next shorter border
            pattern.range("prefix", 0, length - 1);
            pattern.range("suffix", k - length, k - 1);
        } else {
            failure.set(0, k, 0);
            k += 1;
        }
    }
    if length > 0 {
        pattern.range("prefix", 0, -1);
        pattern.range("suffix", 0, -1);
    }
    failure
}

/// Every position of the text at which the pattern occurs.
fn find_all(text: &TracedText, pattern: &TracedText, failure: &TracedGrid, t: &Tracer) -> Vec<i64> {
    let n = text.size() as i64;
    let m = pattern.size() as i64;
    let mut found = Vec::new();
    let mut i: i64 = 0; // the next character of the text to look at; it never moves back
    let mut j: i64 = 0; // how many characters of the pattern match the text just before i
    text.pointer("i", i);
    pattern.pointer("j", j);
    while n - i >= m - j {
        // the rest of the pattern still fits in the rest of the text
        pattern.align(text, i - j);
        while j < m && text.equal(i, pattern, j) {
            i += 1;
            j += 1;
            text.pointer("i", i);
            pattern.pointer("j", j);
        }
        if j == m {
            found.push(i - m);
            for position in i - m..i {
                text.mark(position, "done");
            }
            t.set("matches", joined(&found));
        }
        if j > 0 {
            j = failure.get(0, j - 1); // what matched ends with a border: keep that much
            pattern.pointer("j", j);
        } else {
            i += 1; // not even the first character matched
            text.pointer("i", i);
        }
    }
    found
}

pub fn run(input: &Json, t: &Tracer) {
    let text = t.text("text", input["text"].as_str());
    let pattern = t.text("pattern", input["pattern"].as_str());
    let failure = failure_function(&pattern, t);
    let found = find_all(&text, &pattern, &failure, t);
    if found.is_empty() {
        t.note("The pattern does not occur in the text");
    }
}
