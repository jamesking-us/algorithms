//! Secret scanning by entropy: split each line into tokens and look for the ones that could be a key or a
//! password. Two rules flag a token: it starts with a prefix that known kinds of key carry, or it is long
//! and its characters are spread so evenly (high Shannon entropy per character) that it looks random.
//! English words and identifiers repeat a few letters; random keys do not.

use algoviz::prelude::*;
use std::f64::consts::LN_2;

const SEPARATORS: &[u8] = b" \t=:,;\"'()[]{}<>"; // what ends a token
const LENGTH: usize = 0; // the columns of the table
const DISTINCT: usize = 1;
const ENTROPY: usize = 2;
const PREFIX: usize = 3;
const FLAGGED: usize = 4;

/// Shannon entropy in bits per character: the sum over the distinct characters of -p * log2(p), where p is
/// the share of the token's characters that are that one.
fn entropy(token: &str) -> f64 {
    let mut counts = [0usize; 128];
    for &ch in token.as_bytes() {
        counts[ch as usize] += 1;
    }
    let mut bits = 0.0;
    for &count in &counts {
        if count > 0 {
            let p = count as f64 / token.len() as f64;
            bits -= p * (fmath::log(p) / LN_2);
        }
    }
    bits
}

/// How many different characters the token uses.
fn distinct(token: &str) -> i64 {
    let mut seen = [false; 128];
    let mut count = 0;
    for &ch in token.as_bytes() {
        if !seen[ch as usize] {
            seen[ch as usize] = true;
            count += 1;
        }
    }
    count
}

/// The tokens of a line as (start, end) positions, end exclusive.
fn tokens(line: &str) -> Vec<(usize, usize)> {
    let bytes = line.as_bytes();
    let mut found = Vec::new();
    let mut start: Option<usize> = None;
    for i in 0..=bytes.len() {
        if i < bytes.len() && !SEPARATORS.contains(&bytes[i]) {
            if start.is_none() {
                start = Some(i);
            }
        } else if let Some(s) = start {
            found.push((s, i));
            start = None;
        }
    }
    found
}

struct Scanner {
    prefixes: Vec<String>,
    min_length: usize, // shorter tokens are not looked at
    threshold: f64,    // bits per character at which a long token is flagged
    t: Tracer,
    view: TracedText,
    table: TracedGrid,
    flagged: Vec<String>,
}

impl Scanner {
    fn new(first_line: &str, prefixes: Vec<String>, min_length: usize, threshold: f64, t: &Tracer) -> Scanner {
        let view = t.text("line", first_line);
        let table = t.table("candidates", NO_LABELS, &["length", "distinct", "entropy", "prefix", "flagged"]);
        Scanner { prefixes, min_length, threshold, t: t.clone(), view, table, flagged: Vec::new() }
    }

    /// Show the line, step through its tokens, and judge each one long enough to be a secret.
    fn scan_line(&mut self, number: usize, line: &str) {
        self.t.set("line number", number);
        if number > 1 {
            self.view.splice(0, self.view.size(), line);
        }
        for (start, end) in tokens(line) {
            let token = &line[start..end];
            let length = end - start;
            self.view.range("token", start, end - 1);
            if length < self.min_length {
                continue;
            }
            let label = if length <= 10 { token.to_string() } else { format!("{}..", &token[..8]) };
            let row = self.table.add_labelled_row(&label);
            let bits = entropy(token);
            self.table.set(row, LENGTH, length);
            self.table.set(row, DISTINCT, distinct(token));
            self.table.set_real(row, ENTROPY, bits);
            let reason = self.judge(token, bits);
            self.table.set_text(row, PREFIX, if reason == "prefix" { "yes" } else { "no" });
            if reason == "pass" {
                self.table.set_text(row, FLAGGED, "no");
                self.table.mark(row, FLAGGED, "done");
            } else {
                self.table.set_text(row, FLAGGED, "yes");
                self.table.mark(row, FLAGGED, "rejected");
                for i in start..end {
                    self.view.mark(i, "rejected");
                }
                self.flagged.push(token.to_string());
                self.t.set("flagged", self.flagged.len());
            }
        }
        self.view.range("token", 0, -1);
    }

    /// Why the token is flagged ("prefix" or "entropy"), or "pass".
    fn judge(&self, token: &str, bits: f64) -> &'static str {
        for prefix in &self.prefixes {
            if token.starts_with(prefix.as_str()) {
                return "prefix";
            }
        }
        if bits >= self.threshold {
            return "entropy";
        }
        "pass"
    }
}

pub fn run(input: &Json, t: &Tracer) {
    t.legend("rejected", "Flagged");
    t.legend("done", "Passed");
    let lines = input["lines"].as_string_vec();
    let prefixes = input["prefixes"].as_string_vec();
    let mut scanner = Scanner::new(&lines[0], prefixes, input["min_length"].as_usize(), input["threshold"].as_f64(), t);
    t.set("flagged", 0);
    for (number, line) in lines.iter().enumerate() {
        scanner.scan_line(number + 1, line);
    }
    let count = scanner.flagged.len();
    if count == 0 {
        t.note("Nothing is flagged: the commit goes through");
    } else if count == 1 {
        t.note("1 token is flagged: the commit is stopped until someone looks at it");
    } else {
        t.note(format!("{count} tokens are flagged: the commit is stopped until someone looks at them"));
    }
}
