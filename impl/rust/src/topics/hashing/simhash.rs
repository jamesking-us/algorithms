//! SimHash: a short fingerprint of a document in which similar documents get fingerprints that
//! differ in few bits. Every word votes on every bit, by its hash and its weight, and the sign of
//! each total is the bit.

use algoviz::prelude::*;

const NAMES: &[u8] = b"ABCDEFGH";

fn name_of(d: usize) -> String {
    (NAMES[d] as char).to_string()
}

/// A number computed from every letter of the word.
fn hash_of(word: &str) -> i64 {
    let mut h: i64 = 0;
    for &letter in word.as_bytes() {
        h = (h * 31 + letter as i64) & 0x7FFF_FFFF; // keep 31 bits: the same in every language
    }
    h
}

/// The word's hash cut to `bits` bits: the top bits after multiplying by a constant to mix the letters.
fn word_hash(word: &str, bits: i64) -> i64 {
    let mixed = hash_of(word) * 2_654_435_761 % 4_294_967_296;
    mixed >> (32 - bits)
}

/// x written in `width` binary digits.
fn binary(x: i64, width: i64) -> String {
    (0..width).rev().map(|k| if ((x >> k) & 1) == 1 { '1' } else { '0' }).collect()
}

/// A word of a document, where it first appears, and how often it appears: its weight.
struct Feature {
    word: String,
    start: i64,
    weight: i64,
}

/// Each different word of the document, in order of first appearance.
fn features(document: &str) -> Vec<Feature> {
    let mut found: Vec<Feature> = Vec::new();
    let mut start = 0;
    for word in document.split(' ') {
        if !word.is_empty() {
            let mut seen = false;
            for feature in found.iter_mut() {
                if feature.word == word {
                    feature.weight += 1;
                    seen = true;
                }
            }
            if !seen {
                found.push(Feature { word: word.to_string(), start, weight: 1 });
            }
        }
        start += word.len() as i64 + 1;
    }
    found
}

/// Fingerprints of several documents. Each has two rows in the table: the running total
/// for every bit, and the fingerprint read off from the signs. Column c is bit bits - 1 - c,
/// so a row reads like the binary number.
struct SimHash {
    t: Tracer,
    bits: i64,
    texts: Vec<TracedText>,
    table: TracedGrid,
}

impl SimHash {
    fn new(t: &Tracer, documents: &[String], bits: i64) -> SimHash {
        let texts: Vec<TracedText> = documents
            .iter()
            .enumerate()
            .map(|(d, document)| t.text(&format!("document {}", name_of(d)), document.as_str()))
            .collect();
        let mut rows: Vec<String> = Vec::new();
        for d in 0..documents.len() {
            rows.push(format!("{} totals", name_of(d)));
            rows.push(name_of(d));
        }
        let columns: Vec<String> = (0..bits).rev().map(|bit| bit.to_string()).collect();
        let table = t.table("bits", &rows, &columns);
        t.legend("rejected", "Differ");
        SimHash { t: t.clone(), bits, texts, table }
    }

    /// Add up the words' votes on every bit, then keep the bits whose total is positive.
    fn fingerprint(&mut self, d: usize) -> i64 {
        let text = &self.texts[d];
        let bits = self.bits;
        let totals = 2 * d;
        let mut first = true;
        for feature in features(text.as_str()) {
            text.range("word", feature.start, feature.start + feature.word.len() as i64 - 1);
            let h = word_hash(&feature.word, bits);
            self.t.set("hash", format!("{}: {}, weight {}", feature.word, binary(h, bits), feature.weight));
            for c in 0..bits {
                let vote = if ((h >> (bits - 1 - c)) & 1) == 1 { feature.weight } else { -feature.weight };
                if first {
                    self.table.set(totals, c, vote);
                } else {
                    let total = self.table.value(totals, c) + vote;
                    self.table.set(totals, c, total);
                }
            }
            first = false;
        }
        text.range("word", 1, 0);
        self.t.set("hash", Json::Null);
        let mut fingerprint = 0;
        for c in 0..bits {
            let bit = if self.table.value(totals, c) > 0 { 1 } else { 0 };
            self.table.set(totals + 1, c, bit);
            fingerprint = fingerprint * 2 + bit;
        }
        self.t.set(name_of(d), binary(fingerprint, bits));
        fingerprint
    }

    /// The Hamming distance: in how many bits the two fingerprints differ. Marks those bits.
    fn distance(&self, first: usize, second: usize) -> i64 {
        let mut differ = 0;
        for c in 0..self.bits {
            let a = self.table.get(2 * first + 1, c);
            let b = self.table.get(2 * second + 1, c);
            if a != b {
                self.table.mark(2 * first + 1, c, "rejected");
                self.table.mark(2 * second + 1, c, "rejected");
                differ += 1;
            }
        }
        differ
    }

    fn clear_marks(&self, first: usize, second: usize) {
        for c in 0..self.bits {
            if self.table.value(2 * first + 1, c) != self.table.value(2 * second + 1, c) {
                self.table.mark(2 * first + 1, c, "idle");
                self.table.mark(2 * second + 1, c, "idle");
            }
        }
    }
}

pub fn run(input: &Json, t: &Tracer) {
    let documents = input["documents"].as_string_vec();
    let bits = input["bits"].as_i64();
    let mut simhash = SimHash::new(t, &documents, bits);
    let count = documents.len();
    for d in 0..count {
        simhash.fingerprint(d);
    }
    let mut previous: Option<(usize, usize)> = None;
    for first in 0..count {
        for second in first + 1..count {
            if let Some((a, b)) = previous {
                simhash.clear_marks(a, b);
            }
            let differ = simhash.distance(first, second);
            let pair = format!("{} and {}", name_of(first), name_of(second));
            t.set(&pair, format!("{differ} of {bits} bits differ"));
            t.note(format!("{pair}: the fingerprints differ in {differ} of {bits} bits"));
            previous = Some((first, second));
        }
    }
}
