//! Robin Hood hashing: open addressing where a key far from its home takes the bucket of a
//! key that is closer to its own, so that no key ends up much further away than the rest.

use algoviz::prelude::*;

/// A set of non-negative integers in a fixed number of buckets.
///
/// Each bucket holds at most one key, and with it the key's distance from its home
/// bucket: how many buckets past the one its hash names it had to go.
struct RobinHoodHashSet {
    t: Tracer,
    table: TracedBuckets,
    count: usize,
}

impl RobinHoodHashSet {
    fn new(t: &Tracer, buckets: usize) -> RobinHoodHashSet {
        RobinHoodHashSet { t: t.clone(), table: t.buckets("table", buckets), count: 0 }
    }

    /// The hash function: the bucket a key is tried in first.
    fn home(&self, key: i64) -> usize {
        key.rem_euclid(self.table.count() as i64) as usize
    }

    fn contains(&mut self, key: i64) -> bool {
        self.find(key).is_some()
    }

    /// Add a key. Returns false if it was already there or the table is full.
    fn add(&mut self, key: i64) -> bool {
        if self.count == self.table.count() {
            self.t.note("The table is full");
            return false;
        }
        let mut bucket = self.home(key);
        self.t.set("hash", format!("{key} mod {} = {bucket}", self.table.count()));
        let mut carried = key;
        let mut distance: i64 = 0;
        loop {
            self.table.probe(bucket);
            if self.table.size(bucket) == 0 {
                self.table.put_value(bucket, carried, distance);
                self.count += 1;
                return true;
            }
            let resident = self.table.key(bucket, 0);
            if resident == carried {
                return false;
            }
            let resident_distance = self.table.value(bucket, 0);
            if resident_distance < distance {
                // Take from the rich and give to the poor: the key further from home gets the bucket.
                self.t.note(format!(
                    "{resident} is {resident_distance} from home and {carried} is {distance}: {carried} takes the bucket and {resident} moves on"
                ));
                self.table.remove(bucket, 0);
                self.table.put_value(bucket, carried, distance);
                carried = resident;
                distance = resident_distance;
            }
            bucket = (bucket + 1) % self.table.count();
            distance += 1;
        }
    }

    /// Remove a key and close the gap by moving the keys after it one bucket back.
    fn remove(&mut self, key: i64) -> bool {
        let Some(mut bucket) = self.find(key) else {
            return false;
        };
        self.table.remove(bucket, 0);
        self.count -= 1;
        let mut following = (bucket + 1) % self.table.count();
        while self.table.size(following) == 1 && self.table.value(following, 0) > 0 {
            let moved = self.table.peek_key(following, 0);
            let distance = self.table.value(following, 0);
            self.table.remove(following, 0);
            self.table.put_value(bucket, moved, distance - 1);
            bucket = following;
            following = (bucket + 1) % self.table.count();
        }
        true
    }

    /// The bucket holding the key, if any. Stops as soon as the key could not be further on.
    fn find(&mut self, key: i64) -> Option<usize> {
        let mut bucket = self.home(key);
        self.t.set("hash", format!("{key} mod {} = {bucket}", self.table.count()));
        let mut distance: i64 = 0;
        while distance < self.table.count() as i64 {
            self.table.probe(bucket);
            if self.table.size(bucket) == 0 {
                return None;
            }
            if self.table.key(bucket, 0) == key {
                return Some(bucket);
            }
            if self.table.value(bucket, 0) < distance {
                self.t.note(format!(
                    "{} is nearer its home than {key} would be here, so {key} cannot be further on",
                    self.table.peek_key(bucket, 0)
                ));
                return None;
            }
            bucket = (bucket + 1) % self.table.count();
            distance += 1;
        }
        None
    }
}

pub fn run(input: &Json, t: &Tracer) {
    let mut keys = RobinHoodHashSet::new(t, input["buckets"].as_usize());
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
