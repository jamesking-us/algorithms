//! A hash map with separate chaining, used to count how often each word of a text occurs.

use algoviz::prelude::*;

/// A number computed from every letter of the word, in order.
fn hash_of(word: &str) -> i64 {
    let mut h: i64 = 0;
    for &letter in word.as_bytes() {
        // Keep 31 bits, so every language gets the same number. 64-bit arithmetic cannot overflow here.
        h = (h * 31 + letter as i64) & 0x7fff_ffff;
    }
    h
}

/// A map from words to counts.
///
/// An entry stores the word's hash code as its key and the count as its value. The word
/// itself is only the label shown on screen, so entries are compared by hash code.
struct ChainedHashMap {
    t: Tracer,
    table: TracedBuckets,
    count: usize,
}

impl ChainedHashMap {
    fn new(t: &Tracer, buckets: usize) -> ChainedHashMap {
        ChainedHashMap { t: t.clone(), table: t.buckets("table", buckets), count: 0 }
    }

    /// The count stored for a word, or nothing if the word has no entry.
    fn get(&mut self, word: &str) -> Option<i64> {
        let code = hash_of(word);
        let bucket = self.find_bucket(word, code);
        let Some(i) = self.position(bucket, code) else {
            self.t.note(format!("No entry for {word}"));
            return None;
        };
        Some(self.table.value(bucket, i))
    }

    /// Add one to a word's count, starting a new entry at 1. Returns the new count.
    fn increment(&mut self, word: &str) -> i64 {
        let code = hash_of(word);
        let bucket = self.find_bucket(word, code);
        let Some(i) = self.position(bucket, code) else {
            self.table.put_value_labelled(bucket, code, 1, word);
            self.count += 1;
            return 1;
        };
        let value = self.table.value(bucket, i) + 1;
        self.table.set_value(bucket, i, value);
        value
    }

    /// Reduce the hash code to a bucket number and go to that bucket.
    fn find_bucket(&mut self, word: &str, code: i64) -> usize {
        let count = self.table.count();
        let bucket = (code % count as i64) as usize;
        self.t.set("hash", format!("{word}: {code} mod {count} = {bucket}"));
        self.table.probe(bucket);
        bucket
    }

    /// Where the entry with this hash code is in the bucket's chain, if it is there.
    fn position(&self, bucket: usize, code: i64) -> Option<usize> {
        (0..self.table.size(bucket)).find(|&i| self.table.key(bucket, i) == code)
    }
}

pub fn run(input: &Json, t: &Tracer) {
    let mut counts = ChainedHashMap::new(t, input["buckets"].as_usize());
    for word in input["text"].as_str().split_whitespace() {
        counts.increment(word);
    }
    for lookup in input["lookups"].as_array() {
        counts.get(lookup.as_str());
    }
}
