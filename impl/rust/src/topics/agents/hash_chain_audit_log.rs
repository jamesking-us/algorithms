//! Tamper-evident audit log: every record stores the hash of the record before it, and its own hash covers
//! that stored hash together with its content. Changing an old record changes its hash, which breaks the
//! link from the next record, so checking the chain from the start finds the first record that cannot be
//! trusted. The last hash, kept somewhere the log's writer cannot reach, vouches for the whole log.

use algoviz::prelude::*;

const PREVIOUS: usize = 0; // the columns of the log
const CONTENT: usize = 1;
const HASH: usize = 2;
const GENESIS: u32 = 0; // what the first record stores as its previous hash

/// 32-bit FNV-1a: for each byte, xor it in, then multiply by the FNV prime, keeping 32 bits.
fn fnv1a(text: &str) -> u32 {
    let mut h: u32 = 2166136261;
    for &ch in text.as_bytes() {
        h ^= ch as u32;
        h = h.wrapping_mul(16777619); // wrapping arithmetic keeps the low 32 bits
    }
    h
}

/// Fold a 32-bit hash to 16 bits by xoring its two halves, so that it fits in a cell of the table.
fn fold16(h: u32) -> u32 {
    (h >> 16) ^ (h % 65536)
}

/// A 16-bit hash as four hexadecimal digits.
fn hex4(h: u32) -> String {
    let digits = b"0123456789abcdef";
    let mut out = String::new();
    for shift in [12, 8, 4, 0] {
        out.push(digits[((h >> shift) % 16) as usize] as char);
    }
    out
}

/// A record's hash covers the previous record's hash and its own content.
fn record_hash(previous: u32, content: &str) -> u32 {
    fold16(fnv1a(&format!("{}|{content}", hex4(previous))))
}

struct AuditLog {
    table: TracedGrid,
    previous: Vec<u32>, // what each row stores, column by column
    content: Vec<String>,
    hash: Vec<u32>,
}

impl AuditLog {
    fn new(t: &Tracer) -> AuditLog {
        // grows a row per record
        let table = t.table("log", NO_LABELS, &["previous hash", "record", "hash"]);
        AuditLog { table, previous: Vec::new(), content: Vec::new(), hash: Vec::new() }
    }

    fn size(&self) -> usize {
        self.hash.len()
    }

    fn head(&self) -> u32 {
        self.hash[self.hash.len() - 1]
    }

    /// Add a record that points back at the current last record. Return the new head hash.
    fn append(&mut self, content: &str) -> u32 {
        let previous = self.hash.last().copied().unwrap_or(GENESIS);
        let h = record_hash(previous, content);
        let row = self.table.add_labelled_row(&(self.hash.len() + 1).to_string());
        self.table.set_text(row, PREVIOUS, &hex4(previous));
        self.table.set_text(row, CONTENT, content);
        self.table.set_text(row, HASH, &hex4(h));
        self.previous.push(previous);
        self.content.push(content.to_string());
        self.hash.push(h);
        h
    }

    /// Someone with write access changes the content of one record, and then recomputes the hashes of
    /// `rehash` records from there on, to cover the change.
    fn tamper(&mut self, row: usize, content: &str, rehash: usize) {
        self.content[row] = content.to_string();
        self.table.set_text(row, CONTENT, content);
        self.table.mark(row, CONTENT, "pivot");
        let mut r = row;
        while r < row + rehash && r < self.size() {
            if r > row {
                self.previous[r] = self.hash[r - 1];
                self.table.set_text(r, PREVIOUS, &hex4(self.previous[r]));
                self.table.mark(r, PREVIOUS, "pivot");
            }
            self.hash[r] = record_hash(self.previous[r], &self.content[r]);
            self.table.set_text(r, HASH, &hex4(self.hash[r]));
            self.table.mark(r, HASH, "pivot");
            r += 1;
        }
    }

    /// Walk the chain from the first record. Return the row of the first record that cannot be trusted, or
    /// the number of records if the chain is whole.
    fn verify(&self, t: &Tracer) -> usize {
        let mut expected = GENESIS; // the hash the next record must point back to
        for row in 0..self.size() {
            self.table.mark(row, PREVIOUS, "active");
            if self.previous[row] != expected {
                t.note(format!(
                    "Record {} points back at {}, but record {row} now hashes to {}: record {row} was changed after \
                     record {} was written",
                    row + 1,
                    hex4(self.previous[row]),
                    hex4(expected),
                    row + 1
                ));
                return self.distrust(row - 1);
            }
            self.table.mark(row, HASH, "active");
            let computed = record_hash(self.previous[row], &self.content[row]);
            if computed != self.hash[row] {
                t.note(format!(
                    "Record {} hashes to {}, not the {} stored with it: its content was changed",
                    row + 1,
                    hex4(computed),
                    hex4(self.hash[row])
                ));
                return self.distrust(row);
            }
            for column in [PREVIOUS, CONTENT, HASH] {
                self.table.mark(row, column, "done");
            }
            expected = self.hash[row];
        }
        self.size()
    }

    /// Nothing from the first bad record on can be trusted.
    fn distrust(&self, first: usize) -> usize {
        for row in first..self.size() {
            for column in [PREVIOUS, CONTENT, HASH] {
                self.table.mark(row, column, "rejected");
            }
        }
        first
    }
}

pub fn run(input: &Json, t: &Tracer) {
    t.legend("done", "Verified");
    t.legend("rejected", "Not trusted");
    t.legend("pivot", "Changed");
    let mut log = AuditLog::new(t);
    let mut head = GENESIS;
    for content in input["records"].as_array() {
        head = log.append(content.as_str());
    }
    t.set("head hash, kept elsewhere", hex4(head));
    let records = log.size();
    let mut changed = records; // the row that was changed, if any
    if input.contains("tamper") {
        let change = &input["tamper"];
        changed = change["row"].as_usize();
        log.tamper(changed, change["content"].as_str(), change["rehash"].as_usize());
    }
    let good = log.verify(t);
    if good < records && good > changed {
        t.note(format!(
            "The chain breaks at record {}, but the change was made in record {}: recomputing the hashes after it \
             moved the break later and did not remove it",
            good + 1,
            changed + 1
        ));
    } else if good == 0 {
        t.note(format!("The first record was changed, so none of the {records} records can be trusted"));
    } else if good < records {
        t.note(format!("Records 1 to {good} are intact; records {} to {records} cannot be trusted", good + 1));
    } else if log.head() != head {
        t.set("head hash now", hex4(log.head()));
        log.table.mark(records - 1, HASH, "rejected");
        t.note(format!(
            "Every link checks out, but the last hash is {}, not the {} kept elsewhere: the chain was rewritten from \
             the change to the end",
            hex4(log.head()),
            hex4(head)
        ));
    } else {
        t.note(format!("All {records} records verify, and the last hash matches the copy kept elsewhere"));
    }
}
