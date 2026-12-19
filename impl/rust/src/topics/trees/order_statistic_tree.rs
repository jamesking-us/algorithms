//! An order statistic tree: a binary search tree in which every node knows the size of its subtree, so the k-th smallest key and the rank of a key are each one walk down.

use algoviz::prelude::*;

/// Distinct integer keys in a binary search tree (not rebalanced), each node augmented with its subtree size.
///
/// size(node) = size(node.left) + 1 + size(node.right), shown beside each node as s=.
/// The keys smaller than a node's key within its subtree are exactly those in its left
/// subtree, so size(node.left) says where the node's key stands among them.
struct OrderStatisticTree {
    t: Tracer,
    nodes: TracedNodes,
    root: Option<Node>,
    sizes: Vec<i64>,   // the subtree size of each node, by node id
    marked: Vec<Node>, // nodes the last operation marked
}

impl OrderStatisticTree {
    fn new(t: &Tracer) -> OrderStatisticTree {
        let nodes = t.nodes("tree", "tree");
        t.legend("visited", "Counted as smaller");
        t.legend("rejected", "Larger");
        OrderStatisticTree { t: t.clone(), nodes, root: None, sizes: Vec::new(), marked: Vec::new() }
    }

    /// Add a key as a new leaf, then add one to the size of every node above it. False if it was there.
    fn insert(&mut self, key: i64) -> bool {
        self.clear_marks();
        if self.root.is_none() {
            let root = self.create(key);
            self.root = Some(root);
            self.nodes.pointer("root", root);
            return true;
        }
        let mut path: Vec<Node> = Vec::new();
        let mut cur = self.root;
        while let Some(node) = cur {
            self.nodes.pointer("cur", node);
            let here = self.nodes.value(node);
            if key == here {
                self.t.note(format!("{key} is already stored: nothing changes"));
                self.nodes.drop("cur");
                return false;
            }
            path.push(node);
            cur = if key < here { self.nodes.left(node) } else { self.nodes.right(node) };
        }
        let node = self.create(key);
        let last = *path.last().unwrap();
        if key < self.nodes.peek(last) {
            self.nodes.set_left(last, node);
        } else {
            self.nodes.set_right(last, node);
        }
        self.nodes.pointer("cur", node);
        // Each node on the path now has one more key below it.
        for &above in path.iter().rev() {
            self.nodes.pointer("cur", above);
            self.set_size(above, self.size(Some(above)) + 1);
        }
        self.nodes.drop("cur");
        true
    }

    /// The k-th smallest key, counting from 1, or -1 if there are fewer than k keys.
    fn select(&mut self, mut k: i64) -> i64 {
        self.clear_marks();
        if k < 1 || k > self.size(self.root) {
            self.t.note(format!("There are {} keys: no key is number {k}", self.size(self.root)));
            return -1;
        }
        self.t.set("k", k);
        let mut cur = self.root.unwrap();
        loop {
            self.nodes.pointer("cur", cur);
            let left = self.nodes.left(cur);
            let smaller = self.size(left); // keys below cur that are smaller than cur's key
            if k <= smaller {
                self.mark(cur, "rejected"); // this key and all to its right are too large
                cur = left.unwrap();
            } else if k == smaller + 1 {
                break;
            } else {
                if let Some(left) = left {
                    self.mark(left, "visited");
                }
                self.mark(cur, "visited");
                k -= smaller + 1; // skip this node and its left subtree
                self.t.set("k", k);
                cur = self.nodes.right(cur).unwrap();
            }
        }
        let key = self.nodes.value(cur);
        self.mark(cur, "path");
        self.nodes.drop("cur");
        key
    }

    /// The key's position in sorted order, counting from 1: one more than the number of smaller keys stored.
    fn rank(&mut self, key: i64) -> i64 {
        self.clear_marks();
        let mut smaller = 0;
        self.t.set("smaller", smaller);
        let mut found = false;
        let mut cur = self.root;
        while let Some(node) = cur {
            if found {
                break;
            }
            self.nodes.pointer("cur", node);
            let here = self.nodes.value(node);
            if key < here {
                self.mark(node, "rejected");
                cur = self.nodes.left(node);
            } else {
                let left = self.nodes.left(node);
                if let Some(left) = left {
                    self.mark(left, "visited");
                }
                smaller += self.size(left); // the whole left subtree is smaller
                if key == here {
                    self.mark(node, "path");
                    found = true;
                } else {
                    self.mark(node, "visited");
                    smaller += 1;
                    cur = self.nodes.right(node);
                }
                self.t.set("smaller", smaller);
            }
        }
        if self.root.is_some() {
            self.nodes.drop("cur");
        }
        if found {
            self.t.note(format!("{key} is number {} in sorted order", smaller + 1));
        } else {
            self.t.note(format!(
                "{key} is not stored. {smaller} keys are smaller, so it would be number {}",
                smaller + 1
            ));
        }
        smaller + 1
    }

    fn size(&self, node: Option<Node>) -> i64 {
        match node {
            None => 0,
            Some(node) => self.sizes[node.id()],
        }
    }

    fn set_size(&mut self, node: Node, size: i64) {
        self.sizes[node.id()] = size;
        self.nodes.note(node, format!("s={size}"));
    }

    fn create(&mut self, key: i64) -> Node {
        let node = self.nodes.create(key);
        self.sizes.push(1);
        self.nodes.note(node, "s=1");
        node
    }

    fn mark(&mut self, node: Node, state: &str) {
        self.nodes.mark(node, state);
        self.marked.push(node);
    }

    fn clear_marks(&mut self) {
        for &node in &self.marked {
            self.nodes.mark(node, "idle");
        }
        self.marked.clear();
    }
}

pub fn run(input: &Json, t: &Tracer) {
    let mut tree = OrderStatisticTree::new(t);
    for operation in input["operations"].as_array() {
        let argument = operation[1].as_i64();
        match operation[0].as_str() {
            "insert" => {
                tree.insert(argument);
            }
            "select" => {
                tree.select(argument);
            }
            "rank" => {
                tree.rank(argument);
            }
            _ => {}
        }
    }
}
