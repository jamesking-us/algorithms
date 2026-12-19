//! A hash table with open addressing: every key lives in the bucket array itself, and a
//! collision is resolved by trying the next bucket (linear probing).

use algoviz::prelude::*;

const MAX_LOAD: f64 = 0.5; // grow when more than half the buckets hold a key or a tombstone

/// The bucket holding the key, if any, and the bucket a new key should go in.
struct Search {
    found: Option<usize>,
    free: usize,
}

/// A set of non-negative integers.
struct LinearProbingHashSet {
    t: Tracer,
    table: TracedBuckets,
    tombstone: Vec<bool>, // buckets a key was removed from
    count: usize,
    used: usize,
}

impl LinearProbingHashSet {
    fn new(t: &Tracer, buckets: usize) -> LinearProbingHashSet {
        LinearProbingHashSet {
            t: t.clone(),
            table: t.buckets("table", buckets),
            tombstone: vec![false; buckets],
            count: 0,
            used: 0,
        }
    }

    /// The hash function: the bucket a key is tried in first, its home.
    fn bucket_of(&self, key: i64) -> usize {
        key.rem_euclid(self.table.count() as i64) as usize
    }

    fn contains(&mut self, key: i64) -> bool {
        self.search(key).found.is_some()
    }

    /// Add a key. Returns false if it was already there.
    fn add(&mut self, key: i64) -> bool {
        let result = self.search(key);
        if result.found.is_some() {
            return false;
        }
        if self.tombstone[result.free] {
            self.tombstone[result.free] = false;
            self.table.mark(result.free, "idle"); // reuse the tombstone
        } else {
            self.used += 1;
        }
        self.table.put(result.free, key);
        self.count += 1;
        if self.used as f64 > MAX_LOAD * self.table.count() as f64 {
            self.grow();
        }
        true
    }

    /// Remove a key, leaving a tombstone. Returns false if it was not there.
    fn remove(&mut self, key: i64) -> bool {
        let Some(found) = self.search(key).found else {
            return false;
        };
        self.table.remove(found, 0);
        self.table.mark(found, "rejected");
        self.tombstone[found] = true;
        self.count -= 1;
        true
    }

    /// Every key, bucket by bucket, untraced.
    fn to_vec(&self) -> Vec<i64> {
        (0..self.table.count())
            .filter(|&bucket| self.table.size(bucket) == 1)
            .map(|bucket| self.table.peek_key(bucket, 0))
            .collect()
    }

    /// Probe bucket after bucket from the key's home. A new key goes in the first tombstone
    /// passed, otherwise in the empty bucket that ended the search.
    fn search(&mut self, key: i64) -> Search {
        let mut bucket = self.bucket_of(key);
        self.t.set("hash", format!("{key} mod {} = {bucket}", self.table.count()));
        let mut free: Option<usize> = None;
        loop {
            self.table.probe(bucket);
            if self.table.size(bucket) == 1 {
                if self.table.key(bucket, 0) == key {
                    return Search { found: Some(bucket), free: free.unwrap_or(usize::MAX) };
                }
            } else if self.tombstone[bucket] {
                self.t.note("A tombstone: a key was removed here, so the search goes on");
                if free.is_none() {
                    free = Some(bucket);
                }
            } else {
                return Search { found: None, free: free.unwrap_or(bucket) }; // an empty bucket ends the search
            }
            bucket = (bucket + 1) % self.table.count();
        }
    }

    /// Double the number of buckets and put every key back. Tombstones are not kept.
    fn grow(&mut self) {
        let keys = self.to_vec();
        self.t.note("More than half used: double the buckets and rehash every key");
        self.table.resize(2 * self.table.count());
        self.tombstone = vec![false; self.table.count()];
        self.used = keys.len();
        for key in keys {
            let mut bucket = self.bucket_of(key);
            while self.table.size(bucket) == 1 {
                bucket = (bucket + 1) % self.table.count();
            }
            self.table.put(bucket, key);
        }
    }
}

pub fn run(input: &Json, t: &Tracer) {
    let mut keys = LinearProbingHashSet::new(t, input["buckets"].as_usize());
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
