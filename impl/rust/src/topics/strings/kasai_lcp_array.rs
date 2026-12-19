//! Kasai's algorithm: the LCP array of a text from its suffix array in O(n), carrying the shared length from one suffix to the next.

use algoviz::prelude::*;

const SA: usize = 0; // the rows of the table of sorted suffixes: one column for each place in the order
const LCP: usize = 1;

/// The suffix array, by plain comparison of the suffixes: the input to Kasai's algorithm, not part of it.
fn sorted_suffixes(s: &str) -> Vec<usize> {
    let mut order: Vec<usize> = (0..s.len()).collect();
    order.sort_by(|&a, &b| s.as_bytes()[a..].cmp(&s.as_bytes()[b..]));
    order
}

/// Fill row `lcp` of `order`: entry k is how many leading characters the suffix in place k
/// shares with the suffix in place k - 1, its neighbour in sorted order. Entry 0 is 0.
///
/// The suffixes are taken in the order of the text, so that each is the one before with its first
/// character removed, and the shared length h carries over less one.
fn lcp_array(text: &TracedText, order: &mut TracedGrid, rank: &TracedGrid, t: &Tracer) -> Vec<i64> {
    let n = text.size() as i64;
    let s = text.as_str().to_string();
    let mut suffix = t.text("suffix", s.as_str()); // the suffix at i, whose first character is cut off as i moves on
    let mut neighbour = t.text("neighbour", ""); // the suffix just before it in sorted order
    neighbour.align(&suffix, 0);
    order.set(LCP, 0, 0); // the first suffix has nothing before it
    let mut h: i64 = 0;
    t.set("h", h);
    let mut shown = 0; // how many characters the range "first h" covers
    for i in 0..n {
        if i > 0 {
            suffix.remove(0, 1); // the h - 1 characters still marked are still shared, with the new neighbour too
        }
        text.pointer("i", i);
        let k = rank.get(0, i);
        let mut j: i64 = -1;
        if k == 0 {
            h = 0; // the smallest suffix has no neighbour (h is already 0: a larger h would put a suffix before it)
            text.pointer("j", j);
            neighbour.clear();
        } else {
            j = order.get(SA, k - 1);
            text.pointer("j", j);
            let size = neighbour.size();
            neighbour.splice(0, size, &s[j as usize..]);
        }
        if h > 0 || shown > 0 {
            neighbour.range("first h", 0, h - 1); // known to be shared before any comparison
            shown = h;
        }
        if k == 0 {
            continue;
        }
        while i + h < n && j + h < n && suffix.equal(h, &neighbour, h) {
            suffix.mark(h, "done");
            h += 1;
        }
        order.set(LCP, k, h);
        if h > 0 {
            h -= 1; // the next suffix keeps all but the first of these characters
        }
        t.set("h", h);
    }
    text.pointer("i", -1);
    text.pointer("j", -1);
    if shown > 0 {
        neighbour.range("first h", 0, -1);
    }
    (0..n).map(|k| order.value(LCP, k)).collect()
}

pub fn run(input: &Json, t: &Tracer) {
    t.legend("done", "Shared");
    let s = input["text"].as_str();
    let n = s.len();
    let text = t.text("text", s);
    let places: Vec<String> = (0..n).map(|k| k.to_string()).collect();
    let characters: Vec<String> = s.chars().map(|ch| ch.to_string()).collect();
    let mut order = t.table("sorted", &["sa", "lcp"], &places);
    let mut rank = t.table("rank", &["rank"], &characters);

    // The suffix array is given; its inverse, rank, says where each suffix stands in the order.
    t.note("The suffix array lists the suffixes in sorted order; rank is its inverse");
    let sa = sorted_suffixes(s);
    for k in 0..n {
        order.set(SA, k, sa[k]);
    }
    for k in 0..n {
        let i = order.get(SA, k);
        rank.set(0, i, k);
    }

    let lcp = lcp_array(&text, &mut order, &rank, t);

    // Every substring is the beginning of a suffix; lcp[k] of those beginnings were already counted with the suffix before.
    let total = (n * (n + 1) / 2) as i64;
    let repeated: i64 = lcp.iter().sum();
    t.set("distinct substrings", total - repeated);
    t.note(format!(
        "{total} substrings counted at every place they start, less the {repeated} that lcp says the suffix before already began with: {} distinct",
        total - repeated
    ));
}
