//! An LFU cache: when it is full, it evicts the key that has been used least often, and among
//! those the one that has gone longest without being used. Every operation takes constant time.

use algoviz::prelude::*;

/// At most `capacity` keys with their values, for a capacity of at least 1. Keys and values are integers.
///
/// A table entry holds a key, its value, how often the key has been used, and the key's node.
/// The traced table shows the first two; the others are kept beside it in `uses_at` and `node_at`.
///
/// For every number of uses there is a doubly linked list of the keys used that often, from
/// the least to the most recently used. Each list starts with a header node that holds no
/// key, so that linking and unlinking never meet an empty list: `newer` links lead from the
/// header down the list and `parent` links lead back.
struct LfuCache {
    t: Tracer,
    capacity: usize,
    table: TracedBuckets,
    // uses_at[bucket][i] and node_at[bucket][i] go with entry i of the bucket.
    uses_at: Vec<Vec<usize>>,
    node_at: Vec<Vec<Node>>,
    nodes: TracedNodes,
    headers: Vec<Node>, // headers[u - 1] starts the list of the keys used u times
    last: Vec<Node>,    // last[u - 1] ends that list: its header, while the list is empty
    least: usize,       // the smallest number of uses of any key in the cache
    size: usize,
}

impl LfuCache {
    fn new(t: &Tracer, capacity: usize, buckets: usize) -> LfuCache {
        let mut cache = LfuCache {
            t: t.clone(),
            capacity,
            table: t.buckets("table", buckets),
            uses_at: vec![Vec::new(); buckets],
            node_at: vec![Vec::new(); buckets],
            nodes: t.nodes("lists", "tree"),
            headers: Vec::new(),
            last: Vec::new(),
            least: 0,
            size: 0,
        };
        cache.add_list();
        cache
    }

    /// The value cached for a key, or nothing. A hit counts as one more use of the key.
    fn get(&mut self, key: i64) -> Option<i64> {
        let bucket = self.find_bucket(key);
        let Some(i) = self.position(bucket, key) else {
            self.t.note(format!("Miss: {key} is not in the cache"));
            return None;
        };
        self.use_entry(bucket, i);
        Some(self.table.value(bucket, i))
    }

    /// Cache a value for a key. Changing the value of a cached key counts as a use of it.
    fn put(&mut self, key: i64, value: i64) {
        let bucket = self.find_bucket(key);
        if let Some(i) = self.position(bucket, key) {
            self.table.set_value(bucket, i, value);
            self.use_entry(bucket, i);
            return;
        }
        if self.size == self.capacity {
            self.evict(); // before the new key goes in: with its single use, it would be the victim itself
        }
        self.table.put_value(bucket, key, value);
        let node = self.nodes.create(key);
        self.uses_at[bucket].push(1);
        self.node_at[bucket].push(node);
        self.append(node, 1);
        self.set_least(1);
        self.size += 1;
    }

    /// Start the list for one more use than the longest-used key has had so far.
    fn add_list(&mut self) {
        let uses = self.headers.len() + 1;
        let header = self.nodes.create_labelled(uses, &format!("×{uses}"));
        self.headers.push(header);
        self.last.push(header);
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

    /// Count one more use of an entry: move its node to the end of the next list.
    fn use_entry(&mut self, bucket: usize, i: usize) {
        let node = self.node_at[bucket][i];
        let uses = self.uses_at[bucket][i];
        let before = self.nodes.parent(node).unwrap();
        let after = self.nodes.child(node, "newer");
        if uses == self.headers.len() {
            self.add_list();
        }
        self.append(node, uses + 1); // join the next list first, then close the gap in the old one
        self.close_gap(before, after, uses);
        if after.is_some() {
            self.nodes.set_child(node, "newer", None);
        }
        self.uses_at[bucket][i] = uses + 1;
        if uses == self.least && self.last[uses - 1] == self.headers[uses - 1] {
            self.set_least(uses + 1); // that was the last of the least used keys
        }
    }

    /// Remember the smallest number of uses of any key.
    fn set_least(&mut self, uses: usize) {
        if uses != self.least {
            self.least = uses;
            self.t.set("least uses", uses);
        }
    }

    /// Link a node in at the end of the list for `uses`: it is the most recently used key there.
    fn append(&mut self, node: Node, uses: usize) {
        let last = self.last[uses - 1];
        self.nodes.set_child(last, "newer", node);
        self.nodes.set_parent(node, last);
        self.last[uses - 1] = node;
    }

    /// Join the two neighbours of a node that leaves the list for `uses`. Nothing is searched for.
    fn close_gap(&mut self, before: Node, after: Option<Node>, uses: usize) {
        self.nodes.set_child(before, "newer", after);
        match after {
            None => self.last[uses - 1] = before,
            Some(after) => self.nodes.set_parent(after, before),
        }
    }

    /// Drop the first key of the list for the smallest number of uses.
    fn evict(&mut self) {
        self.t.note("The cache is full: of the keys used least often, evict the least recently used");
        let node = self.nodes.child(self.headers[self.least - 1], "newer").unwrap();
        self.nodes.mark(node, "rejected");
        let key = self.nodes.value(node);
        let bucket = self.find_bucket(key);
        let i = self.position(bucket, key).unwrap();
        self.table.remove(bucket, i);
        self.uses_at[bucket].remove(i);
        self.node_at[bucket].remove(i);
        let after = self.nodes.child(node, "newer");
        self.close_gap(self.headers[self.least - 1], after, self.least);
        self.nodes.free(node);
        self.size -= 1;
    }
}

pub fn run(input: &Json, t: &Tracer) {
    let mut cache = LfuCache::new(t, input["capacity"].as_usize(), input["buckets"].as_usize());
    for operation in input["operations"].as_array() {
        let key = operation[1].as_i64();
        match operation[0].as_str() {
            "get" => {
                cache.get(key);
            }
            "put" => cache.put(key, operation[2].as_i64()),
            _ => {}
        }
    }
}
