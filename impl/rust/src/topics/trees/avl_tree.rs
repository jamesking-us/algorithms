//! An AVL tree: a binary search tree that rotates after every insert to stay balanced.

use algoviz::prelude::*;

struct AvlTree {
    t: Tracer,
    nodes: TracedNodes,
    root: Option<Node>,
    heights: Vec<i64>, // levels in the subtree under each node, by node id
}

impl AvlTree {
    fn new(t: &Tracer) -> AvlTree {
        AvlTree { t: t.clone(), nodes: t.nodes("tree", "tree"), root: None, heights: Vec::new() }
    }

    /// Add a key and restore the balance. Returns false if it was already there.
    fn insert(&mut self, key: i64) -> bool {
        let Some(mut cur) = self.root else {
            let root = self.create(key);
            self.root = Some(root);
            self.nodes.pointer("root", root);
            return true;
        };
        // Walk down as in any binary search tree, remembering the path.
        let mut path: Vec<Node> = Vec::new();
        loop {
            self.nodes.pointer("cur", cur);
            let here = self.nodes.value(cur);
            if key == here {
                self.nodes.drop("cur");
                return false;
            }
            path.push(cur);
            if key < here {
                match self.nodes.left(cur) {
                    None => {
                        let leaf = self.create(key);
                        self.nodes.set_left(cur, leaf);
                        break;
                    }
                    Some(left) => cur = left,
                }
            } else {
                match self.nodes.right(cur) {
                    None => {
                        let leaf = self.create(key);
                        self.nodes.set_right(cur, leaf);
                        break;
                    }
                    Some(right) => cur = right,
                }
            }
        }
        self.nodes.drop("cur");

        // Walk back up the path: only these nodes have a subtree that grew.
        while let Some(node) = path.pop() {
            let top = self.rebalance(node);
            if top != node {
                // A rotation put another node on top of this subtree: tell whoever points to it.
                match path.last() {
                    None => {
                        self.root = Some(top);
                        self.nodes.pointer("root", top);
                    }
                    Some(&parent) if self.nodes.left(parent) == Some(node) => self.nodes.set_left(parent, top),
                    Some(&parent) => self.nodes.set_right(parent, top),
                }
                self.nodes.mark(node, "idle");
            }
        }
        true
    }

    /// Is the key in the tree? The same search as in any binary search tree.
    fn contains(&mut self, key: i64) -> bool {
        if self.root.is_none() {
            return false;
        }
        let mut cur = self.root;
        let mut found = false;
        while let Some(node) = cur {
            if found {
                break;
            }
            self.nodes.pointer("cur", node);
            let here = self.nodes.value(node);
            if key == here {
                found = true;
            } else if key < here {
                cur = self.nodes.left(node);
            } else {
                cur = self.nodes.right(node);
            }
        }
        self.nodes.drop("cur");
        found
    }

    /// The number of levels in the subtree under `node`; 0 for an empty subtree.
    fn height(&self, node: Option<Node>) -> i64 {
        match node {
            None => 0,
            Some(node) => self.heights[node.id()],
        }
    }

    /// Rotate if one side of `node` is two levels taller. Returns the top of the subtree.
    fn rebalance(&mut self, node: Node) -> Node {
        self.update_height(node);
        let balance = self.height(self.nodes.left(node)) - self.height(self.nodes.right(node));
        if balance > 1 {
            self.nodes.mark(node, "active");
            let mut child = self.nodes.left(node).unwrap();
            if self.height(self.nodes.left(child)) >= self.height(self.nodes.right(child)) {
                self.t.note(format!("Left-left case: rotate right at {}", self.nodes.peek(node)));
            } else {
                self.t.note(format!(
                    "Left-right case: rotate left at {}, then right at {}",
                    self.nodes.peek(child),
                    self.nodes.peek(node)
                ));
                child = self.rotate_left(child);
                self.nodes.set_left(node, child);
            }
            return self.rotate_right(node);
        }
        if balance < -1 {
            self.nodes.mark(node, "active");
            let mut child = self.nodes.right(node).unwrap();
            if self.height(self.nodes.right(child)) >= self.height(self.nodes.left(child)) {
                self.t.note(format!("Right-right case: rotate left at {}", self.nodes.peek(node)));
            } else {
                self.t.note(format!(
                    "Right-left case: rotate right at {}, then left at {}",
                    self.nodes.peek(child),
                    self.nodes.peek(node)
                ));
                child = self.rotate_right(child);
                self.nodes.set_right(node, child);
            }
            return self.rotate_left(node);
        }
        node
    }

    /// Lift the left child above `node`. The caller links the returned node in its place.
    fn rotate_right(&mut self, node: Node) -> Node {
        let pivot = self.nodes.left(node).unwrap();
        let between = self.nodes.right(pivot);
        self.nodes.set_left(node, between); // the keys between the two change sides
        self.nodes.set_right(pivot, node);
        self.update_height(node);
        self.update_height(pivot);
        pivot
    }

    /// Lift the right child above `node`. The caller links the returned node in its place.
    fn rotate_left(&mut self, node: Node) -> Node {
        let pivot = self.nodes.right(node).unwrap();
        let between = self.nodes.left(pivot);
        self.nodes.set_right(node, between); // the keys between the two change sides
        self.nodes.set_left(pivot, node);
        self.update_height(node);
        self.update_height(pivot);
        pivot
    }

    /// A new leaf. Its subtree is one level tall.
    fn create(&mut self, key: i64) -> Node {
        self.heights.push(1);
        let node = self.nodes.create(key);
        self.nodes.note(node, "h=1");
        node
    }

    fn update_height(&mut self, node: Node) {
        let updated = 1 + self.height(self.nodes.left(node)).max(self.height(self.nodes.right(node)));
        if updated != self.heights[node.id()] {
            self.heights[node.id()] = updated;
            self.nodes.note(node, format!("h={updated}"));
        }
    }
}

pub fn run(input: &Json, t: &Tracer) {
    let mut tree = AvlTree::new(t);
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
