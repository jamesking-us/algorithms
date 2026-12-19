//! Z algorithm: for every position of a string, how far the text from there on agrees with the string's start.

use algoviz::prelude::*;

const SEPARATOR: char = '$'; // must occur in neither the pattern nor the text

fn joined(positions: &[usize]) -> String {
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

/// z[i] is the length of the longest stretch starting at i that is also a prefix of s.
///
/// z[0] is left empty: the whole string agrees with itself and that says nothing.
fn z_array(s: &TracedText, t: &Tracer) -> TracedGrid {
    let n = s.size() as i64;
    let mut z = t.table("z", &["z"], &characters(s.as_str()));
    let mut left: i64 = 0; // the Z-box s[left..right] is a copy of the prefix s[0..right-left],
    let mut right: i64 = 0; // and of all such copies found so far it is the one that reaches furthest right
    for i in 1..n {
        s.pointer("i", i);
        let mut length = 0;
        if i <= right {
            // Inside the box, position i looks like position i - left of the prefix.
            let mirrored = z.get(0, i - left);
            if mirrored < right - i + 1 {
                z.set(0, i, mirrored); // that stretch ends inside the box: nothing to compare
                continue;
            }
            length = right - i + 1; // it reaches the end of the box: carry on from there
        }
        while i + length < n && s.equal(length, s, i + length) {
            length += 1;
        }
        z.set(0, i, length);
        if length > 0 && i + length - 1 > right {
            left = i;
            right = i + length - 1;
            s.range("box", left, right);
            s.range("prefix", 0, right - left);
        }
    }
    z
}

/// Every position of the text at which the pattern occurs.
fn find_all(text: &str, pattern: &str, t: &Tracer) -> Vec<usize> {
    let m = pattern.len();
    let s = t.text("string", format!("{pattern}{SEPARATOR}{text}"));
    let z = z_array(&s, t);
    let mut found = Vec::new();
    for i in m + 1..s.size() {
        if z.value(0, i) == m as i64 {
            // the whole pattern is repeated here
            found.push(i - m - 1);
            for k in i..i + m {
                s.mark(k, "done");
            }
            t.set("matches", joined(&found));
        }
    }
    found
}

pub fn run(input: &Json, t: &Tracer) {
    if input.contains("pattern") {
        let found = find_all(input["text"].as_str(), input["pattern"].as_str(), t);
        if found.is_empty() {
            t.note("The pattern does not occur in the text");
        }
    } else {
        let s = t.text("string", input["text"].as_str());
        z_array(&s, t);
    }
}
