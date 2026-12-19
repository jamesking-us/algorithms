//! A splay tree: a binary search tree that rotates every key it touches up to the root.

use algoviz::prelude::*;

/// Keys in a binary search tree with no balance information at all.
///
/// Every operation ends by splaying: the node it reached is rotated to the root, two levels
/// at a time. Keys used recently are therefore near the top, and a long path gets about
/// half as long each time it is walked.
struct SplayTree {
    t: Tracer,
    nodes: TracedNodes,
    root: Option<Node>,
}

impl SplayTree {
    fn new(t: &Tracer) -> SplayTree {
        SplayTree { t: t.clone(), nodes: t.nodes("tree", "tree"), root: None }
    }

    /// Is the key in the tree? Either way, the last node on the walk becomes the root.
    fn contains(&mut self, key: i64) -> bool {
        if self.root.is_none() {
            return false;
        }
        let mut path = self.descend(key);
        let last = *path.last().unwrap();
        let found = self.nodes.peek(last) == key;
        if !found {
            self.t.note(format!("{key} is not in the tree: splay the last node on the way, {}", self.nodes.peek(last)));
        }
        self.splay(&mut path, 0);
        found
    }

    /// Add a key as a leaf and splay it to the root. Returns false if it was already there.
    fn insert(&mut self, key: i64) -> bool {
        if self.root.is_none() {
            let root = self.nodes.create(key);
            self.root = Some(root);
            self.nodes.pointer("root", root);
            return true;
        }
        let mut path = self.descend(key);
        let last = *path.last().unwrap();
        let added = self.nodes.peek(last) != key;
        if added {
            let node = self.nodes.create(key);
            if key < self.nodes.peek(last) {
                self.nodes.set_left(last, node);
            } else {
                self.nodes.set_right(last, node);
            }
            path.push(node);
            self.nodes.pointer("cur", node);
        }
        self.splay(&mut path, 0);
        added
    }

    /// Splay the key to the root, cut the root out and join its two subtrees. False if it was not there.
    fn remove(&mut self, key: i64) -> bool {
        if self.root.is_none() {
            return false;
        }
        let mut path = self.descend(key);
        let last = *path.last().unwrap();
        let found = self.nodes.peek(last) == key;
        if !found {
            self.t.note(format!("{key} is not in the tree: splay the last node on the way, {}", self.nodes.peek(last)));
        }
        self.splay(&mut path, 0);
        if !found {
            return false;
        }
        let old = self.root.unwrap();
        match self.nodes.left(old) {
            None => {
                self.t
                    .note(format!("Remove the root {key}: nothing is smaller, so its right subtree is the whole tree"));
                self.root = self.nodes.right(old);
            }
            Some(left) => {
                self.t.note(format!(
                    "Remove the root {key}: splay the largest smaller key to the top of the left subtree, then hang the right subtree from it"
                ));
                path = vec![old];
                let mut cur = Some(left);
                while let Some(node) = cur {
                    self.nodes.pointer("cur", node);
                    path.push(node);
                    cur = self.nodes.right(node);
                }
                self.splay(&mut path, 1);
                let top = self.nodes.left(old).unwrap(); // the largest key on the left: it has no right child
                if let Some(right) = self.nodes.right(old) {
                    self.nodes.set_right(top, right);
                }
                self.root = Some(top);
            }
        }
        self.nodes.pointer("root", self.root);
        self.nodes.free(old);
        true
    }

    /// The number of levels in the tree, untraced.
    fn height(&self) -> i64 {
        let mut tallest = 0;
        let mut stack: Vec<(Node, i64)> = Vec::new();
        if let Some(root) = self.root {
            stack.push((root, 1));
        }
        while let Some((node, level)) = stack.pop() {
            tallest = tallest.max(level);
            for child in [self.nodes.left(node), self.nodes.right(node)].into_iter().flatten() {
                stack.push((child, level + 1));
            }
        }
        tallest
    }

    /// Walk down towards the key. The path ends at its node, or at the last node before the walk fell off.
    fn descend(&mut self, key: i64) -> Vec<Node> {
        let mut path = Vec::new();
        let mut cur = self.root;
        while let Some(node) = cur {
            self.nodes.pointer("cur", node);
            path.push(node);
            let here = self.nodes.value(node);
            if key == here {
                break;
            }
            cur = if key < here { self.nodes.left(node) } else { self.nodes.right(node) };
        }
        self.t.set("depth", path.len() as i64 - 1);
        path
    }

    /// Rotate the last node of the path up until only the first `keep` nodes of the path are above it.
    fn splay(&mut self, path: &mut Vec<Node>, keep: usize) {
        let node = path.pop().unwrap();
        while path.len() > keep {
            let parent = path.pop().unwrap();
            if path.len() == keep {
                let side = if self.nodes.left(parent) == Some(node) { "right" } else { "left" };
                self.t.note(format!(
                    "Zig: {} is one level below the top: a single rotation, {side} at {}",
                    self.nodes.peek(node),
                    self.nodes.peek(parent)
                ));
                self.rotate_up(node, parent, path.last().copied());
                break;
            }
            let grand = path.pop().unwrap();
            let above = path.last().copied();
            let node_is_left = self.nodes.left(parent) == Some(node);
            let parent_is_left = self.nodes.left(grand) == Some(parent);
            if node_is_left == parent_is_left {
                let side = if node_is_left { "right" } else { "left" };
                self.t.note(format!(
                    "Zig-zig: {} and its parent {} are both {} children: rotate {side} at {}, then {side} at {}",
                    self.nodes.peek(node),
                    self.nodes.peek(parent),
                    if node_is_left { "left" } else { "right" },
                    self.nodes.peek(grand),
                    self.nodes.peek(parent)
                ));
                self.rotate_up(parent, grand, above);
                self.rotate_up(node, parent, above);
            } else {
                let first = if node_is_left { "right" } else { "left" };
                let second = if node_is_left { "left" } else { "right" };
                self.t.note(format!(
                    "Zig-zag: {} is a {} child and its parent {} a {} child: rotate {first} at {}, then {second} at {}",
                    self.nodes.peek(node),
                    if node_is_left { "left" } else { "right" },
                    self.nodes.peek(parent),
                    if parent_is_left { "left" } else { "right" },
                    self.nodes.peek(parent),
                    self.nodes.peek(grand)
                ));
                self.rotate_up(node, parent, Some(grand));
                self.rotate_up(node, grand, above);
            }
        }
        self.nodes.drop("cur");
    }

    /// Rotate `node` over its parent, then hang it where the parent was: under `above`, or as the root.
    fn rotate_up(&mut self, node: Node, parent: Node, above: Option<Node>) {
        if self.nodes.left(parent) == Some(node) {
            let between = self.nodes.right(node);
            self.nodes.set_left(parent, between); // the keys between the two change sides
            self.nodes.set_right(node, parent);
        } else {
            let between = self.nodes.left(node);
            self.nodes.set_right(parent, between); // the keys between the two change sides
            self.nodes.set_left(node, parent);
        }
        match above {
            None => {
                self.root = Some(node);
                self.nodes.pointer("root", node);
            }
            Some(above) if self.nodes.left(above) == Some(parent) => self.nodes.set_left(above, node),
            Some(above) => self.nodes.set_right(above, node),
        }
    }
}

pub fn run(input: &Json, t: &Tracer) {
    let mut tree = SplayTree::new(t);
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
        t.set("height", tree.height());
    }
}
