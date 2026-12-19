//! What a hash set is for: asking "have I seen this value before?" without searching a list.

use algoviz::prelude::*;

/// A set of non-negative integers: a hash table with separate chaining.
struct IntHashSet {
    t: Tracer,
    table: TracedBuckets,
    count: usize,
}

impl IntHashSet {
    fn new(t: &Tracer, buckets: usize) -> IntHashSet {
        IntHashSet { t: t.clone(), table: t.buckets("set", buckets), count: 0 }
    }

    /// Add a key. Returns false if it was already there.
    fn add(&mut self, key: i64) -> bool {
        let bucket = self.find_bucket(key);
        if self.position(bucket, key).is_some() {
            return false;
        }
        self.table.put(bucket, key);
        self.count += 1;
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

    /// Hash the key and go to its bucket.
    fn find_bucket(&mut self, key: i64) -> usize {
        let count = self.table.count();
        let bucket = key.rem_euclid(count as i64) as usize;
        self.t.set("hash", format!("{key} mod {count} = {bucket}"));
        self.table.probe(bucket);
        bucket
    }

    /// Where the key is in the bucket's chain, if it is there.
    fn position(&self, bucket: usize, key: i64) -> Option<usize> {
        (0..self.table.size(bucket)).find(|&i| self.table.key(bucket, i) == key)
    }
}

/// Copy the values of `a` to `result`, keeping only the first occurrence of each.
fn unique(a: &TracedArray, seen: &mut IntHashSet, result: &mut TracedList) {
    for i in 0..a.size() {
        a.pointer("i", i);
        let value = a.get(i);
        if seen.add(value) {
            result.append(value);
            a.mark(i, "path");
        } else {
            a.mark(i, "rejected"); // seen before
        }
    }
    a.pointer("i", -1);
}

/// Put the values found in both `a` and `b` in `result`, each one once, in the order of `b`.
fn intersection(a: &TracedArray, b: &TracedArray, seen: &mut IntHashSet, result: &mut TracedList) {
    for i in 0..a.size() {
        a.pointer("i", i);
        let value = a.get(i);
        seen.add(value);
    }
    a.pointer("i", -1);
    for j in 0..b.size() {
        b.pointer("j", j);
        let value = b.get(j);
        if seen.remove(value) {
            // taken out, so a repeat in b is not reported again
            result.append(value);
            b.mark(j, "path");
        } else {
            b.mark(j, "rejected");
        }
    }
    b.pointer("j", -1);
}

pub fn run(input: &Json, t: &Tracer) {
    let a = t.array("a", input["a"].as_i64_vec());
    let task = input["task"].as_str();
    if task == "unique" {
        let mut seen = IntHashSet::new(t, input["buckets"].as_usize());
        let mut result = t.list::<i64>("result");
        unique(&a, &mut seen, &mut result);
    } else if task == "intersection" {
        let b = t.array("b", input["b"].as_i64_vec());
        let mut seen = IntHashSet::new(t, input["buckets"].as_usize());
        let mut result = t.list::<i64>("result");
        intersection(&a, &b, &mut seen, &mut result);
    }
}
