//! Rabin-Karp: compare one number per position, a rolling hash, and characters only when the numbers agree.

use algoviz::prelude::*;

const BASE: i64 = 256; // a string is read as a number with one base-256 digit per character
const MODULUS: i64 = 101; // a small prime: the hashes stay readable, and now and then two strings share one

fn joined(positions: &[usize]) -> String {
    positions
        .iter()
        .map(|position| position.to_string())
        .collect::<Vec<_>>()
        .join(", ")
}

/// The first `length` characters, read as a number in base BASE, modulo MODULUS.
fn hash_of(s: &TracedText, length: usize) -> i64 {
    let mut value = 0;
    for k in 0..length {
        value = (value * BASE + s.get(k) as i64) % MODULUS;
    }
    value
}

/// Every position of the text at which the pattern occurs.
fn find_all(text: &TracedText, pattern: &TracedText, t: &Tracer) -> Vec<usize> {
    let n = text.size();
    let m = pattern.size();
    let mut found = Vec::new();
    if m > n {
        return found;
    }
    let mut high = 1; // the weight of a window's first character: BASE^(m-1) mod MODULUS
    for _ in 0..m.saturating_sub(1) {
        high = high * BASE % MODULUS;
    }
    let target = hash_of(pattern, m);
    t.set("pattern hash", target);
    let mut window = hash_of(text, m);
    let mut spurious = 0;
    let mut start = 0;
    while start + m <= n {
        text.range("window", start, start as i64 + m as i64 - 1);
        t.set("window hash", window);
        if window == target {
            // Equal hashes only say that the strings may be equal: compare them.
            pattern.align(text, start);
            let mut matched = 0;
            while matched < m && text.equal(start + matched, pattern, matched) {
                matched += 1;
            }
            if matched == m {
                found.push(start);
                for i in start..start + m {
                    text.mark(i, "done");
                }
                t.set("matches", joined(&found));
            } else {
                spurious += 1;
                t.set("spurious hits", spurious);
            }
        }
        if start + m < n {
            // Roll the hash: take out the character that leaves the window, bring in the next one.
            let leaving = text.get(start) as i64;
            let entering = text.get(start + m) as i64;
            window = (window + MODULUS - leaving * high % MODULUS) % MODULUS;
            window = (window * BASE + entering) % MODULUS;
        }
        start += 1;
    }
    found
}

pub fn run(input: &Json, t: &Tracer) {
    let text = t.text("text", input["text"].as_str());
    let pattern = t.text("pattern", input["pattern"].as_str());
    let found = find_all(&text, &pattern, t);
    if found.is_empty() {
        t.note("The pattern does not occur in the text");
    }
}
