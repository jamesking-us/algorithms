//! Hopscotch hashing: open addressing in which every key lies within H buckets of its home.
//! An insert finds a free bucket further on and hops it back, key by key, into that range.

use algoviz::prelude::*;

/// A set of non-negative integers, one key to a bucket, each within `reach` buckets of its home.
///
/// Each bucket also shows its key's distance from home, which is always less than `reach`.
struct HopscotchHashSet {
    t: Tracer,
    reach: i64, // H, the size of a neighbourhood
    table: TracedBuckets,
    count: usize,
}

impl HopscotchHashSet {
    fn new(t: &Tracer, buckets: usize, reach: i64) -> HopscotchHashSet {
        HopscotchHashSet { t: t.clone(), reach, table: t.buckets("table", buckets), count: 0 }
    }

    fn n(&self) -> i64 {
        self.table.count() as i64
    }

    /// The hash function: the first bucket of the key's neighbourhood.
    fn home(&self, key: i64) -> i64 {
        key.rem_euclid(self.n())
    }

    /// The bucket holding the key, if any. Looks in the key's neighbourhood and nowhere else.
    fn find(&self, key: i64) -> Option<i64> {
        let start = self.show_home(key);
        for distance in 0..self.reach {
            let bucket = (start + distance) % self.n();
            self.table.probe(bucket);
            if self.table.size(bucket) == 1 && self.table.key(bucket, 0) == key {
                return Some(bucket);
            }
        }
        None
    }

    fn contains(&self, key: i64) -> bool {
        self.find(key).is_some()
    }

    /// Add a key. Returns false if it was already there or no free bucket can be brought near.
    fn add(&mut self, key: i64) -> bool {
        if self.find(key).is_some() {
            return false;
        }
        let n = self.n();
        if self.count as i64 == n {
            self.t.note("The table is full");
            return false;
        }
        let start = self.home(key);
        // Linear probing for the nearest free bucket, which may lie outside the neighbourhood.
        let mut distance = 0;
        let mut free = start;
        self.table.probe(free);
        while self.table.size(free) == 1 {
            distance += 1;
            free = (start + distance) % n;
            self.table.probe(free);
        }
        while distance >= self.reach {
            self.t.note(format!("Bucket {free} is free but {distance} from home: bring it nearer"));
            let hop = self.hop_back(free);
            if hop == 0 {
                self.t.note(format!("No key before bucket {free} may move into it: the table would have to grow"));
                return false;
            }
            free = (free - hop + n) % n;
            distance -= hop;
        }
        self.table.put_value(free, key, distance);
        self.count += 1;
        true
    }

    /// Remove a key. Nothing else moves, and no tombstone is needed.
    fn remove(&mut self, key: i64) -> bool {
        let Some(bucket) = self.find(key) else {
            return false;
        };
        self.table.remove(bucket, 0);
        self.count -= 1;
        true
    }

    fn show_home(&self, key: i64) -> i64 {
        let n = self.n();
        let start = self.home(key);
        let last = (start + self.reach - 1) % n;
        self.t.set("hash", format!("{key} mod {n} = {start}: neighbourhood {start} to {last}"));
        start
    }

    /// Move a key from one of the H - 1 buckets before `free` into it, the furthest that may go.
    ///
    /// A key may move only if it stays within reach of its own home. Returns how far back the
    /// free bucket went, or 0 if no key could move.
    fn hop_back(&mut self, free: i64) -> i64 {
        let n = self.n();
        for back in (1..self.reach).rev() {
            let bucket = (free - back + n) % n;
            self.table.probe(bucket);
            let resident = self.table.key(bucket, 0);
            let moved = self.table.value(bucket, 0) + back; // its distance from home after the move
            if moved < self.reach {
                self.t.note(format!("Key {resident} moves from bucket {bucket} to {free}, {moved} from its home"));
                self.table.remove(bucket, 0);
                self.table.put_value(free, resident, moved);
                return back;
            }
        }
        0
    }
}

pub fn run(input: &Json, t: &Tracer) {
    let mut keys = HopscotchHashSet::new(t, input["buckets"].as_usize(), input["reach"].as_i64());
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
