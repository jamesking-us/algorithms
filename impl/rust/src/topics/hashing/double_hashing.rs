//! Double hashing: open addressing in which a second hash function chooses each key's step,
//! so keys that collide in their first bucket go on to different buckets.

use algoviz::prelude::*;

/// The bucket holding the key, if any, and the bucket a new key should go in, if any.
struct Search {
    found: Option<i64>,
    free: Option<i64>,
}

/// A set of non-negative integers in a table whose number of buckets is prime.
///
/// Key k is tried in buckets h1, h1 + h2, h1 + 2*h2, ... (mod m), with h1 = k mod m and
/// h2 = 1 + k mod (m - 1). The step h2 is never 0 and, m being prime, shares no factor with
/// m, so the sequence visits every bucket before it repeats.
struct DoubleHashingSet {
    t: Tracer,
    table: TracedBuckets,
    tombstone: Vec<bool>, // buckets a key was removed from
    count: usize,
}

impl DoubleHashingSet {
    fn new(t: &Tracer, buckets: usize) -> DoubleHashingSet {
        DoubleHashingSet { t: t.clone(), table: t.buckets("table", buckets), tombstone: vec![false; buckets], count: 0 }
    }

    fn m(&self) -> i64 {
        self.table.count() as i64
    }

    /// The first hash: the bucket a key is tried in first.
    fn home(&self, key: i64) -> i64 {
        key.rem_euclid(self.m())
    }

    /// The second hash: how far apart the buckets a key tries are. From 1 to m - 1.
    fn step(&self, key: i64) -> i64 {
        1 + key.rem_euclid(self.m() - 1)
    }

    fn contains(&self, key: i64) -> bool {
        self.search(key).found.is_some()
    }

    /// Add a key. Returns false if it was already there or the table is full.
    fn add(&mut self, key: i64) -> bool {
        let result = self.search(key);
        if result.found.is_some() {
            return false;
        }
        let Some(free) = result.free else {
            self.t.note(format!("No bucket is free: {key} cannot be added"));
            return false;
        };
        if self.tombstone[free as usize] {
            self.tombstone[free as usize] = false;
            self.table.mark(free, "idle"); // reuse the tombstone
        }
        self.table.put(free, key);
        self.count += 1;
        true
    }

    /// Remove a key, leaving a tombstone. Returns false if it was not there.
    fn remove(&mut self, key: i64) -> bool {
        let Some(found) = self.search(key).found else {
            return false;
        };
        self.table.remove(found, 0);
        self.table.mark(found, "rejected");
        self.tombstone[found as usize] = true;
        self.count -= 1;
        true
    }

    /// Probe the key's sequence of buckets. A new key goes in the first tombstone passed,
    /// otherwise in the empty bucket that ended the search; if there is neither, nowhere.
    fn search(&self, key: i64) -> Search {
        let m = self.m();
        let first = self.home(key);
        let jump = self.step(key);
        self.t.set("h1", format!("{key} mod {m} = {first}"));
        self.t.set("h2", format!("1 + {key} mod {} = {jump}", m - 1));
        let mut bucket = first;
        let mut free: Option<i64> = None;
        let mut sequence = String::new();
        for i in 0..m {
            self.table.probe(bucket);
            if i > 0 {
                sequence += ", ";
            }
            sequence += &bucket.to_string();
            self.t.set("probe", format!("({first} + {i} × {jump}) mod {m} = {bucket}"));
            self.t.set("sequence", sequence.as_str());
            if self.table.size(bucket) == 1 {
                if self.table.key(bucket, 0) == key {
                    return Search { found: Some(bucket), free };
                }
            } else if self.tombstone[bucket as usize] {
                self.t.note("A tombstone: a key was removed here, so the search goes on");
                if free.is_none() {
                    free = Some(bucket);
                }
            } else {
                return Search { found: None, free: free.or(Some(bucket)) }; // an empty bucket ends the search
            }
            bucket = (bucket + jump) % m;
        }
        self.t.note(format!("All {m} buckets probed: there is no empty bucket to stop at"));
        Search { found: None, free }
    }
}

pub fn run(input: &Json, t: &Tracer) {
    let mut keys = DoubleHashingSet::new(t, input["buckets"].as_usize());
    t.legend("rejected", "Tombstone");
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
