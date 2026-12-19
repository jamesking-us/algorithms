//! Suffix array: the suffixes of a text in sorted order, built by prefix doubling, with Kasai's LCP array and a search.

use algoviz::prelude::*;

const RANK: usize = 0; // the rows of the table of keys: one column for each position of the text
const NEXT: usize = 1;
const SA: usize = 0; // the rows of the table of sorted suffixes: one column for each place in the order
const LCP: usize = 1;

struct Tables {
    keys: TracedGrid,
    order: TracedGrid,
}

/// One column label per character.
fn characters(s: &str) -> Vec<String> {
    s.chars().map(|ch| ch.to_string()).collect()
}

/// The key of the suffix at i: its rank and the rank k places on, untraced.
fn pair(keys: &TracedGrid, i: usize) -> (i64, i64) {
    (keys.value(RANK, i), keys.value(NEXT, i))
}

/// Sort the suffixes of a non-empty text by prefix doubling.
///
/// Returns two tables. Row `sa` of the second lists the starting positions of the suffixes
/// in sorted order; row `rank` of the first ends as its inverse, the place of every suffix
/// in that order.
fn suffix_array(text: &TracedText, t: &Tracer) -> Tables {
    let n = text.size();
    let s = text.as_str();
    let places: Vec<String> = (0..n).map(|j| j.to_string()).collect();
    let mut keys = t.table("keys", &["rank", "next"], &characters(s));
    let mut order = t.table("sorted", &["sa", "lcp"], &places);

    // To begin with, a suffix is ranked by its first character alone.
    t.note("Rank every suffix by its first character");
    let mut letters = s.as_bytes().to_vec();
    letters.sort();
    letters.dedup();
    for i in 0..n {
        let rank = letters.iter().position(|&c| c == s.as_bytes()[i]).unwrap();
        keys.set(RANK, i, rank);
    }

    let mut settled = vec![false; n]; // by place in the order: is the suffix there in its final place?
    let mut k = 1; // the ranks say how the suffixes compare on their first k characters
    loop {
        // The first 2k characters of a suffix are its first k, then the first k of the suffix
        // k places on. A suffix that ends before that gets -1, which sorts before every rank.
        t.note(format!("Sort by the first {} characters: pair each rank with the rank {k} to its right", 2 * k));
        for i in 0..n {
            let next = if i + k < n { keys.value(RANK, i + k) } else { -1 };
            keys.set(NEXT, i, next);
        }
        let mut by_pair: Vec<usize> = (0..n).collect();
        by_pair.sort_by_key(|&a| (pair(&keys, a), a));
        for j in 0..n {
            order.set(SA, j, by_pair[j]);
        }

        // Number the pairs in sorted order. Equal pairs are equal first 2k characters: one rank.
        let mut ranks = vec![0; n]; // by place in the order
        for j in 1..n {
            ranks[j] =
                if pair(&keys, by_pair[j]) == pair(&keys, by_pair[j - 1]) { ranks[j - 1] } else { ranks[j - 1] + 1 };
        }
        for j in 0..n {
            keys.set(RANK, by_pair[j], ranks[j]);
            let alone = (j == 0 || ranks[j - 1] != ranks[j]) && (j == n - 1 || ranks[j + 1] != ranks[j]);
            if alone && !settled[j] {
                order.mark(SA, j, "done"); // no other suffix shares its rank: it will not move again
                settled[j] = true;
            }
        }
        if ranks[n - 1] == n - 1 {
            break; // every suffix has a rank of its own: the order is final
        }
        k *= 2;
    }
    Tables { keys, order }
}

/// Kasai's algorithm: fill row `lcp`.
///
/// Entry j is the number of leading characters that the suffix in place j shares with the
/// suffix in place j - 1, its neighbour in sorted order.
fn lcp_array(text: &TracedText, keys: &TracedGrid, order: &mut TracedGrid) {
    let n = text.size() as i64;
    order.set(LCP, 0, 0); // the first suffix has none before it
    let mut shared = 0;
    for i in 0..n {
        // the suffixes in the order of the text: each is the one before with a character removed
        let j = keys.get(RANK, i);
        if j == 0 {
            shared = 0;
            continue;
        }
        let neighbour = order.get(SA, j - 1);
        text.range("suffix", i, n - 1);
        text.range("neighbour", neighbour, n - 1);
        while i + shared < n && neighbour + shared < n && text.equal(i + shared, text, neighbour + shared) {
            shared += 1;
        }
        order.set(LCP, j, shared);
        if shared > 0 {
            shared -= 1; // the next suffix keeps all but the first of these characters
        }
    }
    text.range("suffix", 0, -1);
    text.range("neighbour", 0, -1);
}

/// The longest substring that occurs at least twice: the largest entry of row `lcp`.
fn longest_repeat(text: &TracedText, order: &TracedGrid, t: &Tracer) -> String {
    let mut best = 0;
    for j in 1..text.size() {
        if order.value(LCP, j) > order.value(LCP, best) {
            best = j;
        }
    }
    let length = order.value(LCP, best);
    if length == 0 {
        t.note("Every entry of lcp is 0: no character occurs twice");
        return String::new();
    }
    let start = order.value(SA, best);
    order.mark(LCP, best, "path");
    text.range("repeat", start, start + length - 1);
    let repeat = text.as_str()[start as usize..(start + length) as usize].to_string();
    t.note(format!("The largest entry of lcp is {length}: \"{repeat}\" is the longest substring that occurs twice"));
    repeat
}

/// Compare the suffix that starts at `start` with the pattern.
///
/// Returns -1 if the suffix sorts before the pattern, 0 if it begins with the pattern,
/// and 1 if it sorts after it.
fn compare(text: &TracedText, start: i64, pattern: &TracedText) -> i64 {
    pattern.align(text, start);
    for c in 0..pattern.size() as i64 {
        if start + c == text.size() as i64 {
            return -1; // the suffix ran out first: a string sorts before any longer string it begins
        }
        if !text.equal(start + c, pattern, c) {
            return if text.peek(start + c) < pattern.peek(c) { -1 } else { 1 };
        }
    }
    0
}

/// Every position at which the non-empty pattern occurs in the text, in increasing order.
fn find_all(text: &TracedText, pattern: &TracedText, order: &TracedGrid, t: &Tracer) -> Vec<i64> {
    let n = text.size();
    let m = pattern.size() as i64;
    // Binary search for the first suffix that does not sort before the pattern: its place is in lo..hi.
    let mut lo = 0;
    let mut hi = n;
    let mut begins = false; // does the suffix in place hi begin with the pattern?
    t.set("lo", lo);
    t.set("hi", hi);
    while lo < hi {
        let mid = (lo + hi) / 2;
        let start = order.get(SA, mid);
        let verdict = compare(text, start, pattern);
        if verdict < 0 {
            lo = mid + 1;
            t.set("lo", lo);
        } else {
            hi = mid;
            begins = verdict == 0;
            t.set("hi", hi);
        }
    }

    // The suffixes that begin with the pattern stand together in the order, and lcp says where they stop.
    let mut found = Vec::new();
    if begins {
        let mut j = lo;
        found.push(order.value(SA, j));
        order.mark(SA, j, "path");
        j += 1;
        while j < n && order.get(LCP, j) >= m {
            found.push(order.value(SA, j));
            order.mark(SA, j, "path");
            j += 1;
        }
    }
    found.sort();
    found
}

fn joined(positions: &[i64]) -> String {
    positions.iter().map(|p| p.to_string()).collect::<Vec<_>>().join(", ")
}

pub fn run(input: &Json, t: &Tracer) {
    let text = t.text("text", input["text"].as_str());
    let pattern = if input.contains("pattern") { Some(t.text("pattern", input["pattern"].as_str())) } else { None };
    let mut tables = suffix_array(&text, t);
    lcp_array(&text, &tables.keys, &mut tables.order);
    if let Some(pattern) = &pattern {
        let found = find_all(&text, pattern, &tables.order, t);
        if !found.is_empty() {
            t.set("matches", joined(&found));
        } else {
            t.note("The pattern does not occur in the text");
        }
    } else {
        longest_repeat(&text, &tables.order, t);
    }
}
