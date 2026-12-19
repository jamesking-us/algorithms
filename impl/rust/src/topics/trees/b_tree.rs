//! A B-tree: a search tree whose nodes hold several keys, kept shallow by splitting full nodes.

use algoviz::prelude::*;

/// Keys in a B-tree of a given order: the most children a node may have.
///
/// A node holds at most `order - 1` keys in increasing order. A node that is not a leaf
/// has one more child than it has keys: child `i` holds the keys that lie between key
/// `i - 1` and key `i`. Every leaf is at the same depth.
struct BTree {
    t: Tracer,
    order: usize,
    nodes: TracedNodes,
    root: Option<Node>,
}

impl BTree {
    fn new(t: &Tracer, order: usize) -> BTree {
        BTree { t: t.clone(), order, nodes: t.nodes("tree", "tree"), root: None }
    }

    /// Is the key in the tree? One node on each level is read.
    fn contains(&mut self, key: i64) -> bool {
        let mut node = self.root;
        let mut found = false;
        while let Some(n) = node {
            if found {
                break;
            }
            self.nodes.pointer("cur", n);
            let i = self.find(n, key);
            if i < self.nodes.key_count(n) && self.nodes.peek_key(n, i) == key {
                found = true;
            } else if self.nodes.child_count(n) == 0 {
                node = None;
            } else {
                node = Some(self.nodes.child_at(n, i));
            }
        }
        self.nodes.drop("cur");
        found
    }

    /// Add a key to the leaf where it belongs, then split any node left too full. False if it was there.
    fn insert(&mut self, key: i64) -> bool {
        let Some(mut node) = self.root else {
            let root = self.nodes.create_keys(vec![key]);
            self.root = Some(root);
            self.nodes.pointer("root", root);
            return true;
        };
        // Walk down to a leaf, remembering each node passed and the child taken from it.
        let mut path: Vec<Node> = Vec::new();
        let mut slots: Vec<usize> = Vec::new();
        let mut i;
        loop {
            self.nodes.pointer("cur", node);
            i = self.find(node, key);
            if i < self.nodes.key_count(node) && self.nodes.peek_key(node, i) == key {
                self.nodes.drop("cur");
                return false;
            }
            if self.nodes.child_count(node) == 0 {
                break;
            }
            path.push(node);
            slots.push(i);
            node = self.nodes.child_at(node, i);
        }
        let mut keys = self.nodes.keys(node).to_vec();
        keys.insert(i, key);
        self.nodes.set_keys(node, keys);
        self.nodes.drop("cur");

        // A node with `order` keys has one too many: split it, which may fill the node above.
        while self.nodes.key_count(node) == self.order {
            node = self.split(node, &mut path, &mut slots);
        }
        true
    }

    /// The position in `node` of the first key that is not less than `key`.
    fn find(&self, node: Node, key: i64) -> usize {
        let mut i = 0;
        while i < self.nodes.key_count(node) && self.nodes.key(node, i) < key {
            i += 1;
        }
        i
    }

    /// Move the middle key of `node` up and the keys after it to a new node. Returns the node above.
    fn split(&mut self, node: Node, path: &mut Vec<Node>, slots: &mut Vec<usize>) -> Node {
        let keys = self.nodes.keys(node).to_vec();
        let children = self.nodes.children(node).to_vec();
        let middle = (self.order - 1) / 2;
        self.t.note(format!(
            "{} keys are one too many: move {} up and split the rest around it",
            self.order, keys[middle]
        ));
        let right = self.nodes.create_keys(keys[middle + 1..].to_vec());
        let above;
        match path.pop() {
            None => {
                // The root itself was split: the tree grows a level, at the top.
                above = self.nodes.create_keys(vec![keys[middle]]);
                self.nodes.set_children(above, vec![node, right]);
                self.root = Some(above);
                self.nodes.pointer("root", above);
            }
            Some(parent) => {
                above = parent;
                let slot = slots.pop().unwrap();
                let mut above_keys = self.nodes.keys(above).to_vec();
                above_keys.insert(slot, keys[middle]);
                self.nodes.set_keys(above, above_keys);
                let mut above_children = self.nodes.children(above).to_vec();
                above_children.insert(slot + 1, right);
                self.nodes.set_children(above, above_children);
            }
        }
        if !children.is_empty() {
            self.nodes.set_children(right, children[middle + 1..].to_vec());
            self.nodes.set_children(node, children[..middle + 1].to_vec());
        }
        self.nodes.set_keys(node, keys[..middle].to_vec());
        above
    }
}

pub fn run(input: &Json, t: &Tracer) {
    let order = input["order"].as_usize();
    let mut tree = BTree::new(t, order);
    t.set("order", order);
    for operation in input["operations"].as_array() {
        let key = operation[1].as_i64();
        match operation[0].as_str() {
            "insert" => {
                tree.insert(key);
            }
            "contains" => {
                tree.contains(key);
            }
            _ => {}
        }
    }
}
