//! A scapegoat tree: a binary search tree that rebuilds a whole subtree, perfectly balanced, when a key lands too deep.

use algoviz::prelude::*;

/// The largest h with 1.5^h <= size: no key may be deeper than this. Worked in whole numbers, as 3^h <= size * 2^h.
fn depth_limit(size: i64) -> i64 {
    let mut h = 0;
    let mut threes: i64 = 1;
    let mut twos: i64 = 1;
    while threes * 3 <= size * twos * 2 {
        threes *= 3;
        twos *= 2;
        h += 1;
    }
    h
}

/// Keys in a binary search tree that stores nothing in its nodes but the keys.
///
/// With alpha = 2/3, a node is unbalanced when one of its children holds more than 2/3 of
/// the keys under it. Inserting walks down as in any search tree. If the new key ends deeper
/// than log base 3/2 of the number of keys, some node on the way down must be unbalanced:
/// walking back up and counting subtree sizes finds one, the scapegoat, and its whole
/// subtree is rebuilt perfectly balanced. Laid out in order, the keys of the subtree fill
/// the array below the tree; the middle one becomes the top and each half is rebuilt the
/// same way.
struct ScapegoatTree {
    t: Tracer,
    nodes: TracedNodes,
    order: TracedArray,
    capacity: i64,
    root: Option<Node>,
    size: i64,
}

impl ScapegoatTree {
    fn new(t: &Tracer, capacity: i64) -> ScapegoatTree {
        let nodes = t.nodes("tree", "tree");
        let order = t.array("keys", vec![0; capacity as usize]);
        let tree = ScapegoatTree { t: t.clone(), nodes, order, capacity, root: None, size: 0 };
        tree.order.extent(0, tree.capacity);
        tree
    }

    /// Is the key in the tree? The search of any binary search tree.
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

    /// Add a key as a new leaf; if it is too deep, rebuild the subtree of a scapegoat above it. False if it was there.
    fn insert(&mut self, key: i64) -> bool {
        let Some(mut cur) = self.root else {
            let root = self.nodes.create(key);
            self.root = Some(root);
            self.nodes.pointer("root", root);
            self.size = 1;
            self.t.set("size", self.size);
            return true;
        };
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
                        node = self.nodes.create(key);
                        self.nodes.set_left(cur, node);
                        break;
                    }
                    Some(left) => cur = left,
                }
            } else {
                match self.nodes.right(cur) {
                    None => {
                        node = self.nodes.create(key);
                        self.nodes.set_right(cur, node);
                        break;
                    }
                    Some(right) => cur = right,
                }
            }
        }
        self.nodes.drop("cur");
        self.size += 1;
        let depth = path.len() as i64;
        let limit = depth_limit(self.size);
        self.t.set("size", self.size);
        self.t.set("depth", depth);
        self.t.set("depth limit", limit);
        if depth > limit {
            self.t.note(format!(
                "{key} is at depth {depth}, deeper than {limit}, the limit for {} keys: find a scapegoat",
                self.size
            ));
            self.find_scapegoat(node, &path);
        }
        true
    }

    /// Walk up from the new node, counting subtree sizes, to the first node with a child of more than 2/3 of its size.
    fn find_scapegoat(&mut self, node: Node, path: &[Node]) {
        let mut child = node;
        let mut child_size = 1;
        for k in (0..path.len()).rev() {
            let parent = path[k];
            let sibling =
                if self.nodes.left(parent) == Some(child) { self.nodes.right(parent) } else { self.nodes.left(parent) };
            let parent_size = child_size + self.count(sibling) + 1;
            self.nodes.note(parent, format!("n={parent_size}"));
            if 3 * child_size > 2 * parent_size {
                self.t.note(format!(
                    "{} is the scapegoat: {child_size} of the {parent_size} keys under it are on one side, more than 2/3",
                    self.nodes.peek(parent)
                ));
                self.nodes.mark(parent, "pivot");
                let above = if k > 0 { Some(path[k - 1]) } else { None };
                self.rebuild(parent, above, parent_size);
                for &on_path in &path[k..] {
                    self.nodes.note(on_path, "");
                }
                return;
            }
            child = parent;
            child_size = parent_size;
        }
    }

    /// The number of keys in a subtree, untraced: a real scapegoat tree counts them by walking it.
    fn count(&self, node: Option<Node>) -> i64 {
        match node {
            None => 0,
            Some(node) => 1 + self.count(self.nodes.left(node)) + self.count(self.nodes.right(node)),
        }
    }

    /// Take the subtree under `top` apart into a row of keys in order, then build it again, perfectly balanced.
    fn rebuild(&mut self, top: Node, above: Option<Node>, size: i64) {
        let on_left = above.is_some_and(|above| self.nodes.left(above) == Some(top));
        if let Some(above) = above {
            if on_left {
                self.nodes.set_left(above, None);
            } else {
                self.nodes.set_right(above, None);
            }
        }
        let mut flat = Vec::new();
        self.flatten(top, &mut flat);
        let new_top = self.build(&flat, 0, size - 1).unwrap();
        self.order.range("part", 1, 0);
        self.nodes.mark(top, "idle");
        match above {
            None => {
                self.root = Some(new_top);
                self.nodes.pointer("root", new_top);
            }
            Some(above) if on_left => self.nodes.set_left(above, new_top),
            Some(above) => self.nodes.set_right(above, new_top),
        }
        self.order.extent(0, self.capacity);
    }

    /// An in-order walk that writes each key into the array and unlinks its node.
    fn flatten(&mut self, node: Node, flat: &mut Vec<Node>) {
        let left = self.nodes.left(node);
        let right = self.nodes.right(node);
        if let Some(left) = left {
            self.nodes.set_left(node, None);
            self.flatten(left, flat);
        }
        self.order.set(flat.len(), self.nodes.peek(node));
        flat.push(node);
        if let Some(right) = right {
            self.nodes.set_right(node, None);
            self.flatten(right, flat);
        }
    }

    /// The middle key of flat[lo..hi] on top, and each half built the same way below it.
    fn build(&mut self, flat: &[Node], lo: i64, hi: i64) -> Option<Node> {
        if lo > hi {
            return None;
        }
        self.order.range("part", lo, hi);
        let mid = (lo + hi) / 2;
        let node = flat[mid as usize];
        if let Some(left) = self.build(flat, lo, mid - 1) {
            self.nodes.set_left(node, left);
        }
        if let Some(right) = self.build(flat, mid + 1, hi) {
            self.nodes.set_right(node, right);
        }
        Some(node)
    }
}

pub fn run(input: &Json, t: &Tracer) {
    t.legend("pivot", "Scapegoat");
    let mut inserts = 0;
    for operation in input["operations"].as_array() {
        if operation[0].as_str() == "insert" {
            inserts += 1;
        }
    }
    let mut tree = ScapegoatTree::new(t, inserts.max(1));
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
