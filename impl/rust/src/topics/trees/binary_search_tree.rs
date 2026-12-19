//! A binary search tree: smaller keys to the left of every node, larger keys to the right.

use algoviz::prelude::*;

struct BinarySearchTree {
    nodes: TracedNodes,
    root: Option<Node>,
}

impl BinarySearchTree {
    fn new(t: &Tracer) -> BinarySearchTree {
        BinarySearchTree { nodes: t.nodes("tree", "tree"), root: None }
    }

    /// Add a key. Returns false if it was already there.
    fn insert(&mut self, key: i64) -> bool {
        let Some(mut cur) = self.root else {
            let root = self.nodes.create(key);
            self.root = Some(root);
            self.nodes.pointer("root", root);
            return true;
        };
        loop {
            self.nodes.pointer("cur", cur);
            let here = self.nodes.value(cur);
            if key == here {
                self.nodes.drop("cur");
                return false;
            }
            if key < here {
                match self.nodes.left(cur) {
                    Some(left) => cur = left,
                    None => {
                        let node = self.nodes.create(key);
                        self.nodes.set_left(cur, node);
                        break;
                    }
                }
            } else {
                match self.nodes.right(cur) {
                    Some(right) => cur = right,
                    None => {
                        let node = self.nodes.create(key);
                        self.nodes.set_right(cur, node);
                        break;
                    }
                }
            }
        }
        self.nodes.drop("cur");
        true
    }

    /// Is the key in the tree? Each comparison discards one whole subtree.
    fn contains(&mut self, key: i64) -> bool {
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

    /// Remove a key. Returns false if it was not there.
    fn remove(&mut self, key: i64) -> bool {
        let mut parent: Option<Node> = None;
        let mut cur = self.root;
        while let Some(node) = cur {
            self.nodes.pointer("cur", node);
            let here = self.nodes.value(node);
            if key == here {
                break;
            }
            parent = Some(node);
            cur = if key < here { self.nodes.left(node) } else { self.nodes.right(node) };
        }
        let Some(mut cur) = cur else {
            self.nodes.drop("cur");
            return false;
        };

        if let (Some(_), Some(right)) = (self.nodes.left(cur), self.nodes.right(cur)) {
            // Two children: copy up the next larger key, then remove the node it came from.
            parent = Some(cur);
            let mut successor = right;
            self.nodes.pointer("successor", successor);
            while let Some(left) = self.nodes.left(successor) {
                parent = Some(successor);
                successor = left;
                self.nodes.pointer("successor", successor);
            }
            let moved = self.nodes.value(successor);
            self.nodes.set_value(cur, moved);
            cur = successor;
            self.nodes.drop("successor");
            self.nodes.pointer("cur", cur);
        }

        // Now cur has at most one child, which takes its place.
        let child = self.nodes.left(cur).or(self.nodes.right(cur));
        match parent {
            None => {
                self.root = child;
                self.nodes.pointer("root", self.root);
            }
            Some(parent) if self.nodes.left(parent) == Some(cur) => self.nodes.set_left(parent, child),
            Some(parent) => self.nodes.set_right(parent, child),
        }
        self.nodes.drop("cur");
        self.nodes.free(cur);
        true
    }
}

pub fn run(input: &Json, t: &Tracer) {
    let mut tree = BinarySearchTree::new(t);
    for operation in input["operations"].as_array() {
        let key = operation[1].as_i64();
        match operation[0].as_str() {
            "insert" => {
                tree.insert(key);
            }
            "contains" => {
                tree.contains(key);
            }
            "remove" => {
                tree.remove(key);
            }
            _ => {}
        }
    }
}
