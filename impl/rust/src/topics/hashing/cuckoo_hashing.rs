//! Cuckoo hashing: two tables and two hash functions. Every key is in one of its two homes,
//! so a lookup reads at most two buckets; an insert makes room by pushing a key to its other home.

use algoviz::prelude::*;

const MAX_MOVES: usize = 6; // placements one insert may make before the tables are rebuilt

/// A set of non-negative integers in two tables of the same size, one key to a bucket.
struct CuckooHashSet {
    t: Tracer,
    tables: [TracedBuckets; 2],
    count: usize,
}

impl CuckooHashSet {
    fn new(t: &Tracer, buckets: usize) -> CuckooHashSet {
        CuckooHashSet {
            t: t.clone(),
            tables: [t.buckets("first table", buckets), t.buckets("second table", buckets)],
            count: 0,
        }
    }

    /// The number of buckets in each table.
    fn buckets(&self) -> i64 {
        self.tables[0].count() as i64
    }

    /// The two hash functions: a key's home in the first table (0) and in the second (1).
    fn home(&self, which: usize, key: i64) -> usize {
        let n = self.buckets();
        if which == 0 {
            return key.rem_euclid(n) as usize;
        }
        key.div_euclid(n).rem_euclid(n) as usize
    }

    fn contains(&mut self, key: i64) -> bool {
        self.find(key).is_some()
    }

    /// Add a key. Returns false if it was already there.
    fn add(&mut self, key: i64) -> bool {
        if self.find(key).is_some() {
            return false;
        }
        if let Some(homeless) = self.place(key) {
            self.rebuild(homeless);
        }
        self.count += 1;
        true
    }

    /// Remove a key. Returns false if it was not there.
    fn remove(&mut self, key: i64) -> bool {
        let Some(which) = self.find(key) else {
            return false;
        };
        let bucket = self.home(which, key);
        self.tables[which].remove(bucket, 0);
        self.count -= 1;
        true
    }

    /// Every key: the first table bucket by bucket, then the second. Untraced.
    fn to_vec(&self) -> Vec<i64> {
        let mut keys = Vec::new();
        for table in &self.tables {
            for bucket in 0..table.count() {
                if table.size(bucket) == 1 {
                    keys.push(table.peek_key(bucket, 0));
                }
            }
        }
        keys
    }

    /// Put both hash values of a key in the variables panel.
    fn show_homes(&self, key: i64) {
        let n = self.buckets();
        self.t.set("h1", format!("{key} mod {n} = {}", self.home(0, key)));
        self.t.set("h2", format!("({key} div {n}) mod {n} = {}", self.home(1, key)));
    }

    /// Which table holds the key, if any. Reads the key's two homes and nothing else.
    fn find(&mut self, key: i64) -> Option<usize> {
        self.show_homes(key);
        for which in 0..2 {
            let bucket = self.home(which, key);
            self.tables[which].probe(bucket);
            if self.tables[which].size(bucket) == 1 && self.tables[which].key(bucket, 0) == key {
                return Some(which);
            }
        }
        None
    }

    /// Put a key in its home in the first table, pushing out whatever is there.
    ///
    /// The key pushed out goes to its home in the other table, and so on. Returns `None` once a
    /// key lands in an empty bucket, or the key left without a bucket after MAX_MOVES placements.
    fn place(&mut self, key: i64) -> Option<i64> {
        let mut carried = key;
        let mut which = 0;
        for _ in 0..MAX_MOVES {
            let bucket = self.home(which, carried);
            let table = &mut self.tables[which];
            table.probe(bucket);
            if table.size(bucket) == 0 {
                table.put(bucket, carried);
                return None;
            }
            let evicted = table.key(bucket, 0);
            table.remove(bucket, 0);
            table.put(bucket, carried);
            carried = evicted;
            which = 1 - which;
            let name = if which == 0 { "first" } else { "second" };
            self.t.note(format!("{carried} is pushed out and goes to its home in the {name} table"));
            self.show_homes(carried);
        }
        Some(carried)
    }

    /// Double both tables and place every key again, until every key has a bucket.
    fn rebuild(&mut self, mut homeless: i64) {
        let mut keys = self.to_vec();
        keys.push(homeless);
        loop {
            self.t.note(format!(
                "{MAX_MOVES} placements and {homeless} still has no bucket: grow both tables to {} buckets and place every key again",
                2 * self.buckets()
            ));
            let size = 2 * self.buckets();
            self.tables[0].resize(size);
            self.tables[1].resize(size);
            let mut left: Option<i64> = None;
            for &key in &keys {
                self.show_homes(key);
                left = self.place(key);
                if left.is_some() {
                    break;
                }
            }
            match left {
                None => return,
                Some(key) => homeless = key,
            }
        }
    }
}

pub fn run(input: &Json, t: &Tracer) {
    let mut keys = CuckooHashSet::new(t, input["buckets"].as_usize());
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
