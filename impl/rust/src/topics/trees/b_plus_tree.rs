//! A B+ tree: every key lives in a leaf, the nodes above only steer, and the leaves are linked in order.

use algoviz::prelude::*;

/// Keys in a B+ tree of a given order: the most children an internal node may have.
///
/// A leaf holds at most `order - 1` keys and a link to the next leaf on its right. An
/// internal node holds at most `order - 1` separators and one more child than separators:
/// child `i` holds the keys from separator `i - 1` up to, but not including, separator `i`.
/// Every key is in a leaf, and every leaf is at the same depth.
struct BPlusTree {
    t: Tracer,
    order: usize,
    nodes: TracedNodes,
    root: Option<Node>,
    scanned: Vec<Node>, // leaves still marked by the last range scan
}

impl BPlusTree {
    fn new(t: &Tracer, order: usize) -> BPlusTree {
        BPlusTree { t: t.clone(), order, nodes: t.nodes("tree", "tree"), root: None, scanned: Vec::new() }
    }

    /// Is the key in the tree? The search always goes down to a leaf.
    fn contains(&mut self, key: i64) -> bool {
        self.clear_scan();
        let Some(mut node) = self.root else {
            return false;
        };
        self.nodes.pointer("cur", node);
        while self.nodes.child_count(node) > 0 {
            let i = self.child_for(node, key);
            if i > 0 && self.nodes.peek_key(node, i - 1) == key {
                self.t.note(format!(
                    "{key} is here only as a signpost: if the key is stored, it is in a leaf below, to the right"
                ));
            }
            node = self.nodes.child_at(node, i);
            self.nodes.pointer("cur", node);
        }
        let i = self.position(node, key);
        let found = i < self.nodes.key_count(node) && self.nodes.peek_key(node, i) == key;
        self.nodes.drop("cur");
        found
    }

    /// Add a key to the leaf where it belongs, then split any node left too full. False if it was there.
    fn insert(&mut self, key: i64) -> bool {
        self.clear_scan();
        let Some(mut node) = self.root else {
            let root = self.nodes.create_keys(vec![key]);
            self.root = Some(root);
            self.nodes.pointer("root", root);
            return true;
        };
        // Walk down to a leaf, remembering each node passed and the child taken from it.
        let mut path: Vec<Node> = Vec::new();
        let mut slots: Vec<usize> = Vec::new();
        self.nodes.pointer("cur", node);
        while self.nodes.child_count(node) > 0 {
            let i = self.child_for(node, key);
            path.push(node);
            slots.push(i);
            node = self.nodes.child_at(node, i);
            self.nodes.pointer("cur", node);
        }
        let i = self.position(node, key);
        if i < self.nodes.key_count(node) && self.nodes.peek_key(node, i) == key {
            self.nodes.drop("cur");
            return false;
        }
        let mut keys = self.nodes.keys(node).to_vec();
        keys.insert(i, key);
        self.nodes.set_keys(node, keys);
        self.nodes.drop("cur");

        // A node with `order` keys has one too many. Splitting it adds a separator to the node above.
        if self.nodes.key_count(node) == self.order {
            node = self.split_leaf(node, &mut path, &mut slots);
            while self.nodes.key_count(node) == self.order {
                node = self.split_internal(node, &mut path, &mut slots);
            }
        }
        true
    }

    /// Append every key from `low` to `high` inclusive to `found`, in increasing order.
    fn range_scan(&mut self, low: i64, high: i64, found: &mut TracedList<i64>) {
        self.clear_scan();
        let Some(mut leaf) = self.root else {
            return;
        };
        self.t.note(format!("Keys from {low} to {high}: walk down once, to the leaf where {low} would be"));
        self.nodes.pointer("cur", leaf);
        while self.nodes.child_count(leaf) > 0 {
            leaf = self.nodes.child_at(leaf, self.child_for(leaf, low));
            self.nodes.pointer("cur", leaf);
        }
        self.t.note(format!("Now read along the leaves, following their links, until a key is greater than {high}"));
        let mut past = false;
        loop {
            let mut i = 0;
            while i < self.nodes.key_count(leaf) && !past {
                let key = self.nodes.key(leaf, i);
                if key > high {
                    past = true;
                } else if key >= low {
                    found.append(key);
                }
                i += 1;
            }
            self.nodes.mark(leaf, "visited");
            self.scanned.push(leaf);
            let next = self.nodes.next(leaf);
            match next {
                Some(next) if !past => leaf = next,
                _ => break,
            }
            self.nodes.pointer("cur", leaf);
        }
        self.nodes.drop("cur");
    }

    /// The child of an internal node to follow for `key`: one past the last separator that is not greater.
    fn child_for(&self, node: Node, key: i64) -> usize {
        let mut i = 0;
        while i < self.nodes.key_count(node) && key >= self.nodes.key(node, i) {
            i += 1;
        }
        i
    }

    /// The position in a leaf of the first key that is not less than `key`.
    fn position(&self, leaf: Node, key: i64) -> usize {
        let mut i = 0;
        while i < self.nodes.key_count(leaf) && self.nodes.key(leaf, i) < key {
            i += 1;
        }
        i
    }

    /// Move the upper half of a leaf to a new leaf and COPY its first key up. Returns the node above.
    fn split_leaf(&mut self, leaf: Node, path: &mut Vec<Node>, slots: &mut Vec<usize>) -> Node {
        let keys = self.nodes.keys(leaf).to_vec();
        let middle = self.order / 2;
        self.t.note(format!(
            "{} keys are one too many for a leaf: {} and the keys after it move to a new leaf, and a copy of {} goes up as the separator",
            self.order, keys[middle], keys[middle]
        ));
        let right = self.nodes.create_keys(keys[middle..].to_vec());
        let above = self.add_above(leaf, keys[middle], right, path, slots);
        if let Some(next) = self.nodes.next(leaf) {
            self.nodes.set_next(right, next);
        }
        self.nodes.set_next(leaf, right); // the new leaf takes its place in the chain
        self.nodes.set_keys(leaf, keys[..middle].to_vec());
        above
    }

    /// MOVE the middle separator of an internal node up and those after it to a new node. Returns the node above.
    fn split_internal(&mut self, node: Node, path: &mut Vec<Node>, slots: &mut Vec<usize>) -> Node {
        let keys = self.nodes.keys(node).to_vec();
        let children = self.nodes.children(node).to_vec();
        let middle = self.order / 2;
        self.t.note(format!(
            "{} separators are one too many: {} moves up, and the separators after it move to a new node",
            self.order, keys[middle]
        ));
        let right = self.nodes.create_keys(keys[middle + 1..].to_vec());
        let above = self.add_above(node, keys[middle], right, path, slots);
        self.nodes.set_children(right, children[middle + 1..].to_vec());
        self.nodes.set_children(node, children[..middle + 1].to_vec());
        self.nodes.set_keys(node, keys[..middle].to_vec());
        above
    }

    /// Put `separator` and the new node `right` into the parent of `node`, just after it. Returns the parent.
    fn add_above(
        &mut self,
        node: Node,
        separator: i64,
        right: Node,
        path: &mut Vec<Node>,
        slots: &mut Vec<usize>,
    ) -> Node {
        let Some(above) = path.pop() else {
            // The root itself was split: the tree grows a level, at the top.
            let above = self.nodes.create_keys(vec![separator]);
            self.nodes.set_children(above, vec![node, right]);
            self.root = Some(above);
            self.nodes.pointer("root", above);
            return above;
        };
        let slot = slots.pop().unwrap();
        let mut above_keys = self.nodes.keys(above).to_vec();
        above_keys.insert(slot, separator);
        self.nodes.set_keys(above, above_keys);
        let mut above_children = self.nodes.children(above).to_vec();
        above_children.insert(slot + 1, right);
        self.nodes.set_children(above, above_children);
        above
    }

    /// Remove the marks the last range scan left on the leaves it read.
    fn clear_scan(&mut self) {
        for &leaf in &self.scanned {
            self.nodes.mark(leaf, "idle");
        }
        self.scanned.clear();
    }
}

pub fn run(input: &Json, t: &Tracer) {
    let order = input["order"].as_usize();
    let mut tree = BPlusTree::new(t, order);
    t.set("order", order);
    for operation in input["operations"].as_array() {
        let first = operation[1].as_i64();
        match operation[0].as_str() {
            "insert" => {
                tree.insert(first);
            }
            "contains" => {
                tree.contains(first);
            }
            "range" => {
                let last = operation[2].as_i64();
                let mut found = t.list::<i64>(&format!("keys {first}..{last}"));
                tree.range_scan(first, last, &mut found);
            }
            _ => {}
        }
    }
}
