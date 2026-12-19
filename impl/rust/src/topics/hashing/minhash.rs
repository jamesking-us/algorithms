//! MinHash: estimate how alike two documents are from a short signature of each. For every
//! hash function a signature keeps the smallest hash of the document's shingles, and two
//! documents agree on it with probability equal to their Jaccard similarity.

use algoviz::prelude::*;

const PRIME: i64 = 1009; // hash values run from 0 to 1008
const NAMES: &[u8] = b"ABCDEFGH";

fn name_of(d: usize) -> String {
    (NAMES[d] as char).to_string()
}

/// A distinct number for every shingle: its characters as digits in base 128.
fn shingle_code(text: &str) -> i64 {
    let mut code: i64 = 0;
    for &letter in text.as_bytes() {
        code = code * 128 + letter as i64;
    }
    code
}

/// Hash function number `row`: (a * code + b) mod 1009, with a and b fixed by a formula.
fn hash_value(row: i64, code: i64) -> i64 {
    let a = 211 * (row + 1) % PRIME;
    let b = (97 * (row + 1) + 13) % PRIME;
    (a * code + b) % PRIME
}

/// Every run of `width` consecutive characters, each once, in order of first appearance.
fn shingle_set(text: &str, width: usize) -> Vec<&str> {
    let mut found: Vec<&str> = Vec::new();
    let mut start = 0;
    while start + width <= text.len() {
        let shingle = &text[start..start + width];
        if !found.contains(&shingle) {
            found.push(shingle);
        }
        start += 1;
    }
    found
}

/// The exact Jaccard similarity of two documents' shingle sets, as (shared, together).
fn jaccard(first: &str, second: &str, width: usize) -> (i64, i64) {
    let a = shingle_set(first, width);
    let b = shingle_set(second, width);
    let shared = a.iter().filter(|shingle| b.contains(shingle)).count() as i64;
    (shared, (a.len() + b.len()) as i64 - shared)
}

/// numerator / denominator as a whole percentage, rounded half up, in integer arithmetic.
fn percent(numerator: i64, denominator: i64) -> i64 {
    (200 * numerator + denominator) / (2 * denominator)
}

/// Signatures of several documents: column d of the table is the signature of document d.
struct MinHash {
    t: Tracer,
    width: i64,
    hashes: i64,
    texts: Vec<TracedText>,
    signatures: TracedGrid,
}

impl MinHash {
    fn new(t: &Tracer, documents: &[String], width: i64, hashes: i64) -> MinHash {
        // One text on the stage for each document, named A, B, C...
        let texts: Vec<TracedText> = documents
            .iter()
            .enumerate()
            .map(|(d, document)| t.text(&format!("document {}", name_of(d)), document.as_str()))
            .collect();
        let row_names: Vec<String> = (0..hashes).map(|row| format!("h{}", row + 1)).collect();
        let column_names: Vec<String> = (0..documents.len()).map(name_of).collect();
        let signatures = t.table("signatures", &row_names, &column_names);
        t.legend("done", "Agree");
        t.legend("rejected", "Differ");
        MinHash { t: t.clone(), width, hashes, texts, signatures }
    }

    /// Fill column d: for each hash function, the smallest hash over the document's shingles.
    fn sign(&mut self, d: usize) {
        let text = &self.texts[d];
        let width = self.width;
        for start in 0..text.size() as i64 - width + 1 {
            text.range("shingle", start, start + width - 1);
            let shingle = &text.as_str()[start as usize..(start + width) as usize];
            let hashes: Vec<i64> = (0..self.hashes).map(|row| hash_value(row, shingle_code(shingle))).collect();
            let shown: Vec<String> = hashes.iter().map(|h| h.to_string()).collect();
            self.t.set("hashes", format!("\"{shingle}\": {}", shown.join(", ")));
            for (row, &h) in hashes.iter().enumerate() {
                if start == 0 || h < self.signatures.get(row, d) {
                    self.signatures.set(row, d, h);
                }
            }
        }
        text.range("shingle", 1, 0);
    }

    /// In how many rows the two signatures agree. Marks each pair of cells.
    fn compare(&self, first: usize, second: usize) -> i64 {
        let mut agree = 0;
        for row in 0..self.hashes {
            let left = self.signatures.get(row, first);
            let right = self.signatures.get(row, second);
            let state = if left == right { "done" } else { "rejected" };
            self.signatures.mark(row, first, state);
            self.signatures.mark(row, second, state);
            if left == right {
                agree += 1;
            }
        }
        agree
    }

    fn clear_marks(&self, first: usize, second: usize) {
        for row in 0..self.hashes {
            self.signatures.mark(row, first, "idle");
            self.signatures.mark(row, second, "idle");
        }
    }
}

pub fn run(input: &Json, t: &Tracer) {
    let documents = input["documents"].as_string_vec();
    let width = input["shingle"].as_i64();
    let hashes = input["hashes"].as_i64();
    let mut minhash = MinHash::new(t, &documents, width, hashes);
    let count = documents.len();
    for d in 0..count {
        minhash.sign(d);
    }
    let mut previous: Option<(usize, usize)> = None;
    for first in 0..count {
        for second in first + 1..count {
            if let Some((a, b)) = previous {
                minhash.clear_marks(a, b);
            }
            let agree = minhash.compare(first, second);
            let (shared, together) = jaccard(&documents[first], &documents[second], width as usize);
            let pair = format!("{} and {}", name_of(first), name_of(second));
            let estimate = format!("{agree}/{hashes} = {}%", percent(agree, hashes));
            let truth = format!("{shared}/{together} = {}%", percent(shared, together));
            t.set(&pair, format!("estimate {estimate}, true {truth}"));
            t.note(format!("{pair}: the signatures agree in {estimate} of rows; the shingle sets share {truth}"));
            previous = Some((first, second));
        }
    }
}
