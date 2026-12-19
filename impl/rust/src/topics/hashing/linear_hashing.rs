//! Linear hashing: a hash table that grows one bucket at a time. Each overflow splits the
//! bucket at the split pointer, which sweeps the table in order, whichever bucket overflowed.

use algoviz::prelude::*;

/// A set of non-negative integers in buckets of `capacity` keys, plus overflow chains.
///
/// The table starts with `initial` buckets and may grow to `room`. In round `level` the
/// hash is key mod (initial * 2^level); buckets before the split pointer have already been
/// split this round, and their keys are placed by the next round's hash instead.
struct LinearHashTable {
    t: Tracer,
    initial: i64,
    capacity: usize,
    level: i64,
    split: i64, // the next bucket to split
    table: TracedBuckets,
}

impl LinearHashTable {
    fn new(t: &Tracer, initial: i64, capacity: usize, room: usize) -> LinearHashTable {
        let table =
            LinearHashTable { t: t.clone(), initial, capacity, level: 0, split: 0, table: t.buckets("table", room) };
        t.legend("pivot", "Next to split");
        table.table.mark(0, "pivot");
        table.show();
        table
    }

    /// The number of buckets in use.
    fn buckets(&self) -> i64 {
        (self.initial << self.level) + self.split
    }

    /// The key's bucket: by this round's hash, or the next round's if that bucket is already split.
    fn address(&self, key: i64) -> i64 {
        let size = self.initial << self.level;
        let mut bucket = key.rem_euclid(size);
        if bucket < self.split {
            bucket = key.rem_euclid(2 * size);
            self.t.set(
                "hash",
                format!(
                    "{key} mod {size} = {}, already split: {key} mod {} = {bucket}",
                    key.rem_euclid(size),
                    2 * size
                ),
            );
        } else {
            self.t.set("hash", format!("{key} mod {size} = {bucket}"));
        }
        bucket
    }

    fn contains(&self, key: i64) -> bool {
        self.find(self.address(key), key)
    }

    /// Add a key. Returns false if it was already there. An overflow triggers one split.
    fn add(&mut self, key: i64) -> bool {
        let bucket = self.address(key);
        if self.find(bucket, key) {
            return false;
        }
        let overflow = self.table.size(bucket) >= self.capacity;
        self.table.put(bucket, key);
        if overflow {
            self.t.note(format!(
                "Bucket {bucket} holds more than {} keys: {key} goes on its overflow chain",
                self.capacity
            ));
            self.split_next();
        }
        true
    }

    fn show(&self) {
        self.t.set("level", self.level);
        self.t.set("split pointer", self.split);
        self.t.set("buckets in use", self.buckets());
    }

    fn find(&self, bucket: i64, key: i64) -> bool {
        self.table.probe(bucket);
        (0..self.table.size(bucket)).any(|i| self.table.key(bucket, i) == key)
    }

    /// Split the bucket at the split pointer into itself and one new bucket at the end.
    fn split_next(&mut self) {
        let size = self.initial << self.level;
        if size + self.split == self.table.count() as i64 {
            self.t.note("There is no room for another bucket, so the table does not grow");
            return;
        }
        let old = self.split;
        let fresh = old + size;
        self.t.note(format!(
            "Split bucket {old}, the one at the split pointer: its keys are rehashed mod {}, into {old} or {fresh}",
            2 * size
        ));
        self.table.probe(old);
        let mut i = 0;
        while i < self.table.size(old) {
            let key = self.table.key(old, i);
            if key.rem_euclid(2 * size) == fresh {
                self.table.remove(old, i);
                self.table.put(fresh, key);
            } else {
                i += 1;
            }
        }
        self.table.mark(old, "idle");
        self.split += 1;
        if self.split == size {
            self.level += 1;
            self.split = 0;
            self.t.note(format!(
                "Every bucket of the round is split: the table has {} buckets and the pointer goes back to 0",
                2 * size
            ));
        }
        self.table.mark(self.split, "pivot");
        self.show();
    }
}

pub fn run(input: &Json, t: &Tracer) {
    let mut table =
        LinearHashTable::new(t, input["buckets"].as_i64(), input["capacity"].as_usize(), input["room"].as_usize());
    for operation in input["operations"].as_array() {
        let key = operation[1].as_i64();
        match operation[0].as_str() {
            "add" => {
                table.add(key);
            }
            "contains" => {
                table.contains(key);
            }
            _ => {}
        }
    }
}
