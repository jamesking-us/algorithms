//! Manacher: the longest palindromic substring in linear time, by reusing the palindromes already found.

use algoviz::prelude::*;

const SEPARATOR: char = '#'; // any character will do: separators are only ever compared with separators

/// One column label per character.
fn characters(s: &str) -> Vec<String> {
    s.chars().map(|ch| ch.to_string()).collect()
}

/// The longest substring of the text that reads the same in both directions; the first, if several.
///
/// The work is done on the text with a separator before, between and after its characters:
/// ABBA becomes #A#B#B#A#. There every palindrome has odd length and a single centre, on a
/// letter or on a separator, and its radius is the length of the palindrome in the text.
fn longest_palindrome(text: &str, t: &Tracer) -> String {
    let mut padded = SEPARATOR.to_string();
    for ch in text.chars() {
        padded.push(ch);
        padded.push(SEPARATOR);
    }
    let s = t.text("text", padded);
    let n = s.size() as i64;
    let mut radius = t.table("radius", &["radius"], &characters(s.as_str()));
    let mut centre: i64 = 0; // of the palindromes found so far, the one that reaches furthest right
    let mut right: i64 = 0; // is s[2 * centre - right .. right]
    let mut best: i64 = 0; // the centre with the largest radius
    for i in 0..n {
        s.pointer("i", i);
        let mut r = 0;
        if i < right {
            // Inside that palindrome, i is the mirror image of 2 * centre - i.
            let mirrored = radius.get(0, 2 * centre - i);
            if mirrored < right - i {
                radius.set(0, i, mirrored); // the mirrored palindrome fits inside: nothing to compare
                continue;
            }
            r = right - i; // it reaches the edge: at least this much, maybe more
        }
        while i - r > 0 && i + r + 1 < n && s.equal(i - r - 1, &s, i + r + 1) {
            r += 1;
        }
        radius.set(0, i, r);
        if i + r > right {
            centre = i;
            right = i + r;
            s.range("palindrome", centre - r, right);
            s.pointer("centre", centre);
        }
        if r > radius.value(0, best) {
            best = i;
        }
    }
    let length = radius.value(0, best);
    let mut k = best - length + 1;
    while k < best + length {
        // the letters between the separators
        s.mark(k, "path");
        k += 2;
    }
    let start = (best - length) / 2; // back from positions with separators to positions in the text
    let answer = text[start as usize..(start + length) as usize].to_string();
    t.set("longest palindrome", &answer);
    answer
}

pub fn run(input: &Json, t: &Tracer) {
    longest_palindrome(input["text"].as_str(), t);
}
