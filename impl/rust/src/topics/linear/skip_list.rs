//! A skip list: a sorted linked list with express lanes, built by tossing coins.

use algoviz::prelude::*;

/// The name of the link at each level. Level 0 is the ordinary list; the others are express lanes.
const LINKS: [&str; 4] = ["next", "L1", "L2", "L3"];

/// Sorted keys in a linked list where some nodes also link far ahead.
///
/// Every node is on level 0. Each node is also on level 1 with probability one half, on
/// level 2 with probability one quarter, and so on, decided by coin tosses when it is made.
struct SkipList {
    t: Tracer,
    max_height: usize,
    prng: Prng,
    nodes: TracedNodes,
    head: Node,
    height: usize, // the number of levels in use
}

impl SkipList {
    fn new(t: &Tracer, max_height: usize, prng: Prng) -> SkipList {
        let mut nodes = t.nodes("list", "list");
        // A node before every key, tall enough to start every lane.
        let head = nodes.create_labelled(0, "start");
        nodes.pointer("head", head);
        SkipList { t: t.clone(), max_height, prng, nodes, head, height: 1 }
    }

    fn contains(&mut self, key: i64) -> bool {
        let before = self.predecessors(key);
        let ahead = self.nodes.next(before[0]);
        self.nodes.drop("cur");
        ahead.is_some_and(|ahead| self.nodes.peek(ahead) == key)
    }

    /// Add a key at a height chosen by coin tosses. Returns false if it was already there.
    fn insert(&mut self, key: i64) -> bool {
        let before = self.predecessors(key);
        let ahead = self.nodes.next(before[0]);
        if ahead.is_some_and(|ahead| self.nodes.peek(ahead) == key) {
            self.nodes.drop("cur");
            return false;
        }
        let height = self.toss_height();
        self.t.set("height", height);
        if height > self.height {
            self.height = height; // the lanes above start at the head, which `before` already holds
        }
        let node = self.nodes.create(key);
        for (level, link) in LINKS.iter().enumerate().take(height) {
            let previous = before[level];
            if let Some(after) = self.nodes.child(previous, link) {
                self.nodes.set_child(node, link, after);
            }
            self.nodes.set_child(previous, link, node);
        }
        self.nodes.drop("cur");
        true
    }

    /// Unlink a key from every lane it is on. Returns false if it was not there.
    fn remove(&mut self, key: i64) -> bool {
        let before = self.predecessors(key);
        let target = match self.nodes.next(before[0]) {
            Some(target) if self.nodes.peek(target) == key => target,
            _ => {
                self.nodes.drop("cur");
                return false;
            }
        };
        for (level, link) in LINKS.iter().enumerate().take(self.height) {
            let previous = before[level];
            if self.nodes.child(previous, link) != Some(target) {
                break;
            }
            let after = self.nodes.child(target, link);
            self.nodes.set_child(previous, link, after);
        }
        self.nodes.free(target);
        while self.height > 1 && self.nodes.child(self.head, LINKS[self.height - 1]).is_none() {
            self.height -= 1;
        }
        self.nodes.drop("cur");
        true
    }

    /// At each level, the last node whose key is less than `key`. Found from the top lane down.
    fn predecessors(&mut self, key: i64) -> Vec<Node> {
        let mut before = vec![self.head; self.max_height];
        let mut cur = self.head;
        self.nodes.pointer("cur", cur);
        for level in (0..self.height).rev() {
            self.t.set("level", level);
            let mut ahead = self.nodes.child(cur, LINKS[level]);
            while let Some(node) = ahead {
                if self.nodes.value(node) >= key {
                    break;
                }
                cur = node;
                self.nodes.pointer("cur", cur);
                ahead = self.nodes.child(cur, LINKS[level]);
            }
            before[level] = cur;
        }
        before
    }

    /// One level, and one more for each head tossed in a row, up to the limit.
    fn toss_height(&mut self) -> usize {
        let mut height = 1;
        while height < self.max_height && self.prng.next_int(2) == 1 {
            height += 1;
        }
        height
    }
}

pub fn run(input: &Json, t: &Tracer) {
    let prng = Prng::new(input["seed"].as_u64());
    let mut items = SkipList::new(t, input["max_height"].as_usize(), prng);
    for operation in input["operations"].as_array() {
        let key = operation[1].as_i64();
        match operation[0].as_str() {
            "insert" => {
                items.insert(key);
            }
            "contains" => {
                items.contains(key);
            }
            "remove" => {
                items.remove(key);
            }
            _ => {}
        }
    }
}
