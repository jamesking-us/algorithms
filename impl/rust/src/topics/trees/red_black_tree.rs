//! A red-black tree: a binary search tree kept balanced by colouring nodes and a few rotations.

use algoviz::prelude::*;

/// Keys in a binary search tree that obeys the red-black rules.
///
/// 1. Every node is red or black, and the root is black.
/// 2. A red node never has a red child.
/// 3. Every path from the root down to an empty place passes the same number of black nodes.
struct RedBlackTree {
    t: Tracer,
    nodes: TracedNodes,
    root: Option<Node>,
    red: Vec<bool>, // the colour of each node, by node id
}

impl RedBlackTree {
    fn new(t: &Tracer) -> RedBlackTree {
        RedBlackTree { t: t.clone(), nodes: t.nodes("tree", "tree"), root: None, red: Vec::new() }
    }

    /// Add a key and repair the colours. Returns false if it was already there.
    fn insert(&mut self, key: i64) -> bool {
        let Some(mut cur) = self.root else {
            let root = self.create(key);
            self.root = Some(root);
            self.nodes.pointer("root", root);
            self.paint(root, "black");
            return true;
        };
        // Walk down as in any binary search tree, remembering the path.
        let mut path: Vec<Node> = Vec::new();
        let node;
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
                        node = self.create(key);
                        self.nodes.set_left(cur, node);
                        break;
                    }
                    Some(left) => cur = left,
                }
            } else {
                match self.nodes.right(cur) {
                    None => {
                        node = self.create(key);
                        self.nodes.set_right(cur, node);
                        break;
                    }
                    Some(right) => cur = right,
                }
            }
        }
        self.nodes.drop("cur");
        self.repair(node, &mut path);
        true
    }

    /// Is the key in the tree? The same search as in any binary search tree; colours play no part.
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

    /// An empty place counts as black.
    fn is_red(&self, node: Option<Node>) -> bool {
        node.is_some_and(|node| self.red[node.id()])
    }

    fn name(&self, node: Node) -> String {
        self.nodes.peek(node).to_string()
    }

    /// `node` is red. While its parent is red too, push the problem up or rotate it away.
    fn repair(&mut self, mut node: Node, path: &mut Vec<Node>) {
        while !path.is_empty() && self.is_red(path.last().copied()) {
            let mut parent = path.pop().unwrap();
            let grandparent = path.pop().unwrap(); // exists and is black: a red parent is never the root
            let on_left = self.nodes.left(grandparent) == Some(parent);
            let uncle = if on_left { self.nodes.right(grandparent) } else { self.nodes.left(grandparent) };
            if let Some(uncle) = uncle.filter(|&uncle| self.is_red(Some(uncle))) {
                self.t.note(format!(
                    "{} and its parent {} are both red, and the uncle {} is red: recolour and move up",
                    self.name(node),
                    self.name(parent),
                    self.name(uncle)
                ));
                self.paint(parent, "black");
                self.paint(uncle, "black");
                self.paint(grandparent, "red");
                node = grandparent;
                continue;
            }
            let top;
            if on_left {
                if self.nodes.right(parent) == Some(node) {
                    self.t.note(format!(
                        "{} and its parent {} are both red, the uncle is black, and {} is on the inside: rotate left at {} first",
                        self.name(node),
                        self.name(parent),
                        self.name(node),
                        self.name(parent)
                    ));
                    let lifted = self.rotate_left(parent);
                    self.nodes.set_left(grandparent, lifted);
                    parent = node;
                }
                self.t.note(format!(
                    "Rotate right at {} and swap the colours of {} and {}",
                    self.name(grandparent),
                    self.name(parent),
                    self.name(grandparent)
                ));
                top = self.rotate_right(grandparent);
            } else {
                if self.nodes.left(parent) == Some(node) {
                    self.t.note(format!(
                        "{} and its parent {} are both red, the uncle is black, and {} is on the inside: rotate right at {} first",
                        self.name(node),
                        self.name(parent),
                        self.name(node),
                        self.name(parent)
                    ));
                    let lifted = self.rotate_right(parent);
                    self.nodes.set_right(grandparent, lifted);
                    parent = node;
                }
                self.t.note(format!(
                    "Rotate left at {} and swap the colours of {} and {}",
                    self.name(grandparent),
                    self.name(parent),
                    self.name(grandparent)
                ));
                top = self.rotate_left(grandparent);
            }
            // A rotation put another node on top of this subtree: tell whoever points to it.
            match path.last() {
                None => {
                    self.root = Some(top);
                    self.nodes.pointer("root", top);
                }
                Some(&above) if self.nodes.left(above) == Some(grandparent) => self.nodes.set_left(above, top),
                Some(&above) => self.nodes.set_right(above, top),
            }
            self.paint(parent, "black");
            self.paint(grandparent, "red");
            return;
        }
        if path.is_empty() && self.is_red(Some(node)) {
            self.t.note(format!("{} is the root: colour it black", self.name(node)));
            self.paint(node, "black");
        }
    }

    /// Lift the left child above `node`. The caller links the returned node in its place.
    fn rotate_right(&mut self, node: Node) -> Node {
        let pivot = self.nodes.left(node).unwrap();
        let between = self.nodes.right(pivot);
        self.nodes.set_left(node, between); // the keys between the two change sides
        self.nodes.set_right(pivot, node);
        pivot
    }

    /// Lift the right child above `node`. The caller links the returned node in its place.
    fn rotate_left(&mut self, node: Node) -> Node {
        let pivot = self.nodes.right(node).unwrap();
        let between = self.nodes.left(pivot);
        self.nodes.set_right(node, between); // the keys between the two change sides
        self.nodes.set_left(pivot, node);
        pivot
    }

    /// A new leaf. It is red, which leaves the count of black nodes on every path as it was.
    fn create(&mut self, key: i64) -> Node {
        self.red.push(true);
        let node = self.nodes.create(key);
        self.nodes.colour(node, "red");
        node
    }

    fn paint(&mut self, node: Node, colour: &str) {
        self.red[node.id()] = colour == "red";
        self.nodes.colour(node, colour);
    }
}

pub fn run(input: &Json, t: &Tracer) {
    let mut tree = RedBlackTree::new(t);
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
