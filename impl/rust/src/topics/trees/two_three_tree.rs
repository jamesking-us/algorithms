//! A 2-3 tree: a search tree of 2-nodes and 3-nodes whose leaves are all at the same depth.

use algoviz::prelude::*;

/// Keys in a 2-3 tree.
///
/// A 2-node holds one key and, unless it is a leaf, two children; a 3-node holds two keys
/// and three children. Child i holds the keys between key i - 1 and key i. A new key goes
/// into a leaf. A leaf that then holds three keys is a 4-node, which is not allowed: it
/// splits into two 2-nodes and pushes its middle key up into its parent, which may split in
/// turn. Only a split of the root makes the tree taller, by one level at the top.
struct TwoThreeTree {
    t: Tracer,
    nodes: TracedNodes,
    root: Option<Node>,
    height: i64,
}

impl TwoThreeTree {
    fn new(t: &Tracer) -> TwoThreeTree {
        TwoThreeTree { t: t.clone(), nodes: t.nodes("tree", "tree"), root: None, height: 0 }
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

    /// Add a key to the leaf where its search ends, then split any 4-node on the way back up. False if it was there.
    fn insert(&mut self, key: i64) -> bool {
        let Some(mut node) = self.root else {
            let root = self.nodes.create_keys(vec![key]);
            self.root = Some(root);
            self.nodes.pointer("root", root);
            self.grow();
            return true;
        };
        // Walk down to a leaf, remembering the nodes passed.
        let mut path: Vec<Node> = Vec::new();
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
            node = self.nodes.child_at(node, i);
        }
        let mut keys = self.nodes.keys(node).to_vec();
        keys.insert(i, key);
        self.nodes.set_keys(node, keys);
        self.nodes.drop("cur");

        while self.nodes.key_count(node) == 3 {
            node = self.split(node, &mut path);
        }
        true
    }

    /// The position in `node` of the first key that is not less than `key`: which child to follow.
    fn find(&self, node: Node, key: i64) -> usize {
        let mut i = 0;
        while i < self.nodes.key_count(node) && self.nodes.key(node, i) < key {
            i += 1;
        }
        i
    }

    /// Split the 4-node `node` into two 2-nodes and push its middle key up. Returns the node above.
    fn split(&mut self, node: Node, path: &mut Vec<Node>) -> Node {
        let small = self.nodes.peek_key(node, 0);
        let middle = self.nodes.peek_key(node, 1);
        let large = self.nodes.peek_key(node, 2);
        let children = self.nodes.children(node).to_vec();
        self.t.note(format!(
            "[{small}, {middle}, {large}] is a 4-node: push {middle} up, keep {small} and {large} as two 2-nodes"
        ));
        let right = self.nodes.create_keys(vec![large]);
        let above;
        match path.pop() {
            None => {
                // The root itself split: a new root above it, and every leaf is one level deeper.
                above = self.nodes.create_keys(vec![middle]);
                self.nodes.set_children(above, vec![node, right]);
                self.root = Some(above);
                self.nodes.pointer("root", above);
                self.grow();
            }
            Some(parent) => {
                above = parent;
                let mut above_children = self.nodes.children(above).to_vec();
                let slot = above_children.iter().position(|&child| child == node).unwrap();
                let mut above_keys = self.nodes.keys(above).to_vec();
                above_keys.insert(slot, middle);
                self.nodes.set_keys(above, above_keys);
                above_children.insert(slot + 1, right);
                self.nodes.set_children(above, above_children);
            }
        }
        if !children.is_empty() {
            self.nodes.set_children(right, vec![children[2], children[3]]);
            self.nodes.set_children(node, vec![children[0], children[1]]);
        }
        self.nodes.set_keys(node, vec![small]);
        above
    }

    fn grow(&mut self) {
        self.height += 1;
        self.t.set("height", self.height);
    }
}

pub fn run(input: &Json, t: &Tracer) {
    let mut tree = TwoThreeTree::new(t);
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
