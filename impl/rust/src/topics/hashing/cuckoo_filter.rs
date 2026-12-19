//! A cuckoo filter: a few bits per word answer "was this word added?" with "definitely not"
//! or "probably yes". It keeps a short fingerprint of each word in one of two buckets, and unlike
//! a Bloom filter it can remove a word again.

use algoviz::prelude::*;

const FINGERPRINTS: i64 = 15; // fingerprints run from 1 to 15: four bits, with 0 kept for "empty"
const MAX_KICKS: usize = 8; // fingerprints one insert may push out before the filter counts as full

/// A number computed from every letter of the word. Each multiplier gives a different function.
fn hash_of(word: &str, multiplier: i64) -> i64 {
    let mut h: i64 = 0;
    for &letter in word.as_bytes() {
        h = (h * multiplier + letter as i64) & 0x7FFF_FFFF; // keep 31 bits: the same in every language
    }
    h
}

/// A hash of the fingerprint alone, so that either bucket can be found from the other.
fn fingerprint_hash(fingerprint: i64) -> i64 {
    fingerprint * 2_654_435_761 % 4_294_967_296 / 65536
}

/// The word's fingerprint and its two buckets.
struct Located {
    fingerprint: i64,
    first: i64,
    second: i64,
}

/// A multiset of words stored as fingerprints in buckets of `slots` entries each.
///
/// The number of buckets must be a power of two, at least 2, so that `i xor offset(f)` always
/// names another bucket and applying it twice leads back to `i`.
struct CuckooFilter {
    t: Tracer,
    slots: usize,
    prng: Prng,
    table: TracedBuckets,
    stash: i64, // a fingerprint with no bucket after a failed insert; 0 when there is none
    stash_bucket: i64,
}

impl CuckooFilter {
    fn new(t: &Tracer, buckets: usize, slots: usize, seed: u64) -> CuckooFilter {
        CuckooFilter {
            t: t.clone(),
            slots,
            prng: Prng::new(seed),
            table: t.buckets("filter", buckets),
            stash: 0,
            stash_bucket: 0,
        }
    }

    fn fingerprint(&self, word: &str) -> i64 {
        hash_of(word, 37) % FINGERPRINTS + 1
    }

    fn first_bucket(&self, word: &str) -> i64 {
        hash_of(word, 31) % self.table.count() as i64
    }

    /// What to xor a bucket number with to reach the other bucket: from 1 to buckets - 1, never 0.
    fn offset(&self, fingerprint: i64) -> i64 {
        1 + fingerprint_hash(fingerprint) % (self.table.count() as i64 - 1)
    }

    /// The fingerprint's other bucket, worked out from this one and the fingerprint alone.
    fn other_bucket(&self, bucket: i64, fingerprint: i64) -> i64 {
        bucket ^ self.offset(fingerprint)
    }

    /// Store the word's fingerprint. Returns false if the filter is already full.
    fn add(&mut self, word: &str) -> bool {
        if self.stash != 0 {
            self.t.note("The filter is full: a fingerprint is already waiting in the stash");
            return false;
        }
        let at = self.locate(word);
        let mut fingerprint = at.fingerprint;
        for bucket in [at.first, at.second] {
            self.table.probe(bucket);
            if self.table.size(bucket) < self.slots {
                self.table.put(bucket, fingerprint);
                return true;
            }
        }
        // Both buckets are full: push a fingerprint out and send it to its other bucket.
        let mut bucket = if self.prng.next_int(2) == 0 { at.first } else { at.second };
        for _ in 0..MAX_KICKS {
            let victim_slot = self.prng.next_int(self.slots);
            let victim = self.table.key(bucket, victim_slot);
            self.table.remove(bucket, victim_slot);
            self.table.put(bucket, fingerprint);
            fingerprint = victim;
            bucket = self.other_bucket(bucket, fingerprint);
            self.t.note(format!("Fingerprint {fingerprint} is pushed out and goes to its other bucket, {bucket}"));
            self.table.probe(bucket);
            if self.table.size(bucket) < self.slots {
                self.table.put(bucket, fingerprint);
                return true;
            }
        }
        self.t
            .note(format!("{MAX_KICKS} fingerprints moved and {fingerprint} still has no room: keep it in the stash"));
        self.stash = fingerprint;
        self.stash_bucket = bucket;
        self.t.set("stash", format!("{fingerprint} (bucket {bucket})"));
        true
    }

    /// False means the word was never added. True means it probably was.
    fn might_contain(&self, word: &str) -> bool {
        let at = self.locate(word);
        if self.find(at.first, at.fingerprint).is_some() || self.find(at.second, at.fingerprint).is_some() {
            self.t.note(format!(
                "{word}: probably added, because fingerprint {} is in one of its buckets",
                at.fingerprint
            ));
            return true;
        }
        if self.in_stash(&at) {
            self.t.note(format!("{word}: probably added, because fingerprint {} is in the stash", at.fingerprint));
            return true;
        }
        self.t
            .note(format!("{word}: definitely not added, because neither bucket holds fingerprint {}", at.fingerprint));
        false
    }

    /// Remove one copy of the word's fingerprint. Only remove words that were added.
    fn remove(&mut self, word: &str) -> bool {
        let at = self.locate(word);
        for bucket in [at.first, at.second] {
            if let Some(i) = self.find(bucket, at.fingerprint) {
                self.table.remove(bucket, i);
                return true;
            }
        }
        if self.in_stash(&at) {
            self.stash = 0;
            self.t.set("stash", Json::Null);
            return true;
        }
        false
    }

    /// The word's fingerprint and its two buckets, shown in the variables panel.
    fn locate(&self, word: &str) -> Located {
        let fingerprint = self.fingerprint(word);
        let first = self.first_bucket(word);
        let second = self.other_bucket(first, fingerprint);
        self.t.set("fingerprint", format!("{word}: {fingerprint}"));
        self.t.set("buckets", format!("i1 = {first}, i2 = {first} xor {} = {second}", self.offset(fingerprint)));
        Located { fingerprint, first, second }
    }

    /// Where the fingerprint is in the bucket, if it is there.
    fn find(&self, bucket: i64, fingerprint: i64) -> Option<usize> {
        self.table.probe(bucket);
        (0..self.table.size(bucket)).find(|&i| self.table.key(bucket, i) == fingerprint)
    }

    fn in_stash(&self, at: &Located) -> bool {
        self.stash == at.fingerprint && (self.stash_bucket == at.first || self.stash_bucket == at.second)
    }
}

pub fn run(input: &Json, t: &Tracer) {
    let mut words =
        CuckooFilter::new(t, input["buckets"].as_usize(), input["slots"].as_usize(), input["seed"].as_u64());
    for operation in input["operations"].as_array() {
        let word = operation[1].as_str();
        match operation[0].as_str() {
            "add" => {
                words.add(word);
            }
            "query" => {
                words.might_contain(word);
            }
            "remove" => {
                words.remove(word);
            }
            _ => {}
        }
    }
}
