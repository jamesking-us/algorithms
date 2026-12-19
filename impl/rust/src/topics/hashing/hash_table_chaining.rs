//! A hash table with separate chaining: each bucket holds a list of the keys that hash to it.

use algoviz::prelude::*;

const MAX_LOAD: f64 = 1.0; // grow when there are more keys than buckets

/// A set of non-negative integers.
struct ChainedHashSet {
    t: Tracer,
    table: TracedBuckets,
    count: usize,
}

impl ChainedHashSet {
    fn new(t: &Tracer, buckets: usize) -> ChainedHashSet {
        ChainedHashSet { t: t.clone(), table: t.buckets("table", buckets), count: 0 }
    }

    /// The hash function: which bucket a key belongs in.
    fn bucket_of(&self, key: i64) -> usize {
        key.rem_euclid(self.table.count() as i64) as usize
    }

    fn contains(&mut self, key: i64) -> bool {
        let bucket = self.find_bucket(key);
        self.position(bucket, key).is_some()
    }

    /// Add a key. Returns false if it was already there.
    fn add(&mut self, key: i64) -> bool {
        let bucket = self.find_bucket(key);
        if self.position(bucket, key).is_some() {
            return false;
        }
        self.table.put(bucket, key);
        self.count += 1;
        if self.count as f64 > MAX_LOAD * self.table.count() as f64 {
            self.grow();
        }
        true
    }

    /// Remove a key. Returns false if it was not there.
    fn remove(&mut self, key: i64) -> bool {
        let bucket = self.find_bucket(key);
        let Some(i) = self.position(bucket, key) else {
            return false;
        };
        self.table.remove(bucket, i);
        self.count -= 1;
        true
    }

    /// Every key, bucket by bucket, untraced.
    fn to_vec(&self) -> Vec<i64> {
        let mut keys = Vec::new();
        for bucket in 0..self.table.count() {
            for i in 0..self.table.size(bucket) {
                keys.push(self.table.peek_key(bucket, i));
            }
        }
        keys
    }

    /// Where the key is in the bucket's chain, if it is there. Compares one entry at a time.
    fn position(&self, bucket: usize, key: i64) -> Option<usize> {
        (0..self.table.size(bucket)).find(|&i| self.table.key(bucket, i) == key)
    }

    /// Hash the key and go to its bucket.
    fn find_bucket(&mut self, key: i64) -> usize {
        let bucket = self.bucket_of(key);
        self.t.set("hash", format!("{key} mod {} = {bucket}", self.table.count()));
        self.table.probe(bucket);
        bucket
    }

    /// Double the number of buckets and put every key in its new bucket.
    fn grow(&mut self) {
        let keys = self.to_vec();
        self.t.note("Too full: double the buckets and rehash every key");
        self.table.resize(2 * self.table.count());
        for key in keys {
            let bucket = self.bucket_of(key);
            self.table.put(bucket, key);
        }
    }
}

pub fn run(input: &Json, t: &Tracer) {
    let mut keys = ChainedHashSet::new(t, input["buckets"].as_usize());
    for operation in input["operations"].as_array() {
        let key = operation[1].as_i64();
        match operation[0].as_str() {
            "add" => {
                keys.add(key);
            }
            "contains" => {
                keys.contains(key);
            }
            "remove" => {
                keys.remove(key);
            }
            _ => {}
        }
    }
}
