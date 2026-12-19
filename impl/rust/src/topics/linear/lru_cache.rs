//! An LRU cache: a hash table finds a key at once, and a doubly linked list keeps the keys
//! in order of use, so the least recently used one can be evicted when the cache is full.

use algoviz::prelude::*;

/// At most `capacity` keys with their values. Keys and values are integers.
///
/// A table entry holds a key, its value and the key's node in the list. The traced table
/// shows the first two; the nodes are kept beside it in `node_at`.
struct LruCache {
    t: Tracer,
    capacity: usize,
    table: TracedBuckets,
    node_at: Vec<Vec<Node>>, // node_at[bucket][i] goes with entry i
    nodes: TracedNodes,
    head: Option<Node>, // the most recently used key
    tail: Option<Node>, // the least recently used key
    size: usize,
}

impl LruCache {
    fn new(t: &Tracer, capacity: usize, buckets: usize) -> LruCache {
        LruCache {
            t: t.clone(),
            capacity,
            table: t.buckets("table", buckets),
            node_at: vec![Vec::new(); buckets],
            nodes: t.nodes("list", "list"),
            head: None,
            tail: None,
            size: 0,
        }
    }

    /// The value cached for a key, or nothing. A hit makes the key the most recently used.
    fn get(&mut self, key: i64) -> Option<i64> {
        let bucket = self.find_bucket(key);
        let Some(i) = self.position(bucket, key) else {
            self.t.note(format!("Miss: {key} is not in the cache"));
            return None;
        };
        self.move_to_front(self.node_at[bucket][i]);
        Some(self.table.value(bucket, i))
    }

    /// Cache a value for a key, making the key the most recently used.
    fn put(&mut self, key: i64, value: i64) {
        let bucket = self.find_bucket(key);
        if let Some(i) = self.position(bucket, key) {
            self.table.set_value(bucket, i, value);
            self.move_to_front(self.node_at[bucket][i]);
            return;
        }
        self.table.put_value(bucket, key, value);
        let node = self.nodes.create(key);
        self.node_at[bucket].push(node);
        self.push_front(node);
        self.size += 1;
        if self.size > self.capacity {
            self.evict();
        }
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

    /// Link a new node in before the head.
    fn push_front(&mut self, node: Node) {
        match self.head {
            None => {
                self.tail = Some(node);
                self.nodes.pointer("tail", self.tail);
            }
            Some(head) => {
                self.nodes.set_next(node, head);
                self.nodes.set_prev(head, node);
            }
        }
        self.head = Some(node);
        self.nodes.pointer("head", self.head);
    }

    /// Unlink a node from where it is and link it in before the head. Nothing is searched for.
    fn move_to_front(&mut self, node: Node) {
        if Some(node) == self.head {
            return;
        }
        let before = self.nodes.prev(node).unwrap();
        let after = self.nodes.next(node);
        self.nodes.set_next(before, after);
        match after {
            None => {
                self.tail = Some(before);
                self.nodes.pointer("tail", self.tail);
            }
            Some(after) => self.nodes.set_prev(after, before),
        }
        let head = self.head.unwrap();
        self.nodes.set_prev(node, None);
        self.nodes.set_next(node, head);
        self.nodes.set_prev(head, node);
        self.head = Some(node);
        self.nodes.pointer("head", self.head);
    }

    /// Drop the least recently used key: the one in the tail node.
    fn evict(&mut self) {
        self.t.note("One key too many: evict the least recently used, at the tail");
        let node = self.tail.unwrap();
        let key = self.nodes.value(node);
        let bucket = self.find_bucket(key);
        let i = self.position(bucket, key).unwrap();
        self.table.remove(bucket, i);
        self.node_at[bucket].remove(i);
        self.tail = self.nodes.prev(node);
        self.nodes.pointer("tail", self.tail);
        match self.tail {
            None => {
                self.head = None;
                self.nodes.pointer("head", self.head);
            }
            Some(tail) => self.nodes.set_next(tail, None),
        }
        self.nodes.free(node);
        self.size -= 1;
    }
}

pub fn run(input: &Json, t: &Tracer) {
    let mut cache = LruCache::new(t, input["capacity"].as_usize(), input["buckets"].as_usize());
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
