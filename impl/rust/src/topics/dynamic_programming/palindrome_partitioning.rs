//! Palindrome partitioning: cut a string into the fewest pieces that each read the same both ways.

use algoviz::prelude::*;

/// One label per character.
fn labels(s: &[u8]) -> Vec<String> {
    s.iter().map(|&ch| (ch as char).to_string()).collect()
}

/// Return the pieces of a split of s into palindromes that uses the fewest cuts.
fn palindrome_partitioning(s: &str, t: &Tracer) -> Vec<String> {
    let n = s.len();
    let text = t.text("text", s);
    // palindrome[i][j]: 1 if s[i..j] is a palindrome
    let mut palindrome = t.table("palindrome", &labels(s.as_bytes()), &labels(s.as_bytes()));
    // cuts[j]: the fewest cuts that split s[0..j] into palindromes
    let mut cuts = t.table("cuts", &["fewest"], &labels(s.as_bytes()));
    let mut start = vec![0usize; n]; // where the last piece of that best split begins

    // A substring is a palindrome when its ends match and what lies between them is one.
    for length in 1..=n {
        let mut i = 0;
        while i + length <= n {
            let j = i + length - 1;
            if !text.equal(i, &text, j) {
                palindrome.set(i, j, 0);
            } else if length <= 2 {
                palindrome.set(i, j, 1); // nothing lies between the ends
            } else {
                let inside = palindrome.get(i + 1, j - 1);
                palindrome.set(i, j, inside);
            }
            i += 1;
        }
    }

    // The last piece of a split of s[0..j] is some palindrome s[i..j]; before it comes a shorter prefix.
    for j in 0..n {
        text.range("piece", 0, j);
        let whole = palindrome.get(0, j);
        if whole == 1 {
            cuts.set(0, j, 0); // the whole prefix is a palindrome: no cut needed
            continue;
        }
        let mut best = -1;
        for i in 1..=j {
            text.range("piece", i, j);
            if palindrome.get(i, j) == 1 {
                let before = cuts.get(0, i - 1);
                if best == -1 || before + 1 < best {
                    best = before + 1;
                    start[j] = i;
                }
            }
        }
        cuts.set(0, j, best);
    }
    text.range("piece", 1, 0);
    if n == 0 {
        return Vec::new();
    }
    t.set("fewest cuts", cuts.value(0, n - 1));

    // Walk back: each step takes off the last piece of the best split.
    let mut pieces = Vec::new();
    let mut j = n as i64 - 1;
    while j >= 0 {
        let i = start[j as usize];
        cuts.mark(0, j, "path");
        palindrome.mark(i, j, "path");
        pieces.push(s[i..=j as usize].to_string());
        j = i as i64 - 1;
    }
    pieces.reverse();
    let joined = pieces.join(" | ");
    t.set("pieces", joined.as_str());
    pieces
}

pub fn run(input: &Json, t: &Tracer) {
    palindrome_partitioning(input["text"].as_str(), t);
}
