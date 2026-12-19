//! A persistent segment tree: each point update makes a new version by copying one path of nodes, and every old version can still be queried.

use algoviz::prelude::*;

/// Range sums over every version of an array of integers.
///
/// A node stands for a stretch values[lo..hi] and holds its sum. Nodes are never changed
/// once they are finished. An update copies the nodes on the path from a version's root
/// down to the changed leaf, about log n of them; each copy links to one new child and
/// to one old child that the two versions share. A version is nothing but its root.
struct PersistentSegmentTree {
    t: Tracer,
    n: i64,
    values: TracedArray,
    nodes: TracedNodes,
    roots: Vec<Node>,  // the root of each version
    marked: Vec<Node>, // nodes the last operation marked
}

impl PersistentSegmentTree {
    fn new(t: &Tracer, values: Vec<i64>) -> PersistentSegmentTree {
        let n = values.len() as i64;
        let values = t.array("values", values);
        let nodes = t.nodes("tree", "tree");
        let mut tree = PersistentSegmentTree { t: t.clone(), n, values, nodes, roots: Vec::new(), marked: Vec::new() };
        t.legend("frontier", "New copy");
        t.legend("tree", "Shared");
        t.note("Build version 0: each node gets the sum of its stretch, from its two children");
        let root = tree.build(0, n - 1);
        tree.add_version(root);
        t.note("The values show version 0. A new version writes nothing here: only new nodes");
        tree
    }

    /// A new version: `version` with values[index] set to `value`. Returns its number.
    fn update(&mut self, version: usize, index: i64, value: i64) -> usize {
        self.clear_marks();
        self.values.range("query", 0, -1);
        self.t.note(format!("Version {}: version {version} with position {index} set to {value}", self.roots.len()));
        let root = self.update_at(self.roots[version], 0, self.n - 1, index, value);
        self.add_version(root);
        self.roots.len() - 1
    }

    /// The sum of values[lo..hi] in the given version, both ends included.
    fn range_sum(&mut self, version: usize, lo: i64, hi: i64) -> i64 {
        self.clear_marks();
        self.values.range("query", lo, hi);
        self.t.note(format!("Sum positions {lo} to {hi} in version {version}, starting from its root"));
        let total = self.sum(self.roots[version], 0, self.n - 1, lo, hi);
        self.t.set("sum", total);
        total
    }

    /// The subtree for values[lo..hi].
    fn build(&mut self, lo: i64, hi: i64) -> Node {
        if lo == hi {
            let value = self.values.get(lo);
            return self.nodes.create(value);
        }
        let node = self.nodes.create(0);
        let mid = (lo + hi) / 2;
        let left = self.build(lo, mid);
        self.nodes.set_left(node, left);
        let right = self.build(mid + 1, hi);
        self.nodes.set_right(node, right);
        let left_sum = self.nodes.value(left);
        let right_sum = self.nodes.value(right);
        self.nodes.set_value(node, left_sum + right_sum);
        node
    }

    /// A copy of the old subtree for values[lo..hi] with values[index] changed. Only the path is copied.
    fn update_at(&mut self, old: Node, lo: i64, hi: i64, index: i64, value: i64) -> Node {
        self.show_span(lo, hi);
        if lo == hi {
            let leaf = self.nodes.create(value);
            self.mark(leaf, "frontier");
            return leaf;
        }
        let old_sum = self.nodes.value(old);
        let copy = self.nodes.create(old_sum); // the same sum for now, and soon the same children but one
        self.mark(copy, "frontier");
        let mid = (lo + hi) / 2;
        if index <= mid {
            let shared = self.nodes.right(old).unwrap();
            self.nodes.set_right(copy, shared);
            self.mark(shared, "tree");
            let changed = self.update_at(self.nodes.left(old).unwrap(), lo, mid, index, value);
            self.nodes.set_left(copy, changed);
        } else {
            let shared = self.nodes.left(old).unwrap();
            self.nodes.set_left(copy, shared);
            self.mark(shared, "tree");
            let changed = self.update_at(self.nodes.right(old).unwrap(), mid + 1, hi, index, value);
            self.nodes.set_right(copy, changed);
        }
        self.show_span(lo, hi);
        let left_sum = self.nodes.value(self.nodes.left(copy).unwrap());
        let right_sum = self.nodes.value(self.nodes.right(copy).unwrap());
        self.nodes.set_value(copy, left_sum + right_sum);
        copy
    }

    fn sum(&mut self, node: Node, node_lo: i64, node_hi: i64, lo: i64, hi: i64) -> i64 {
        self.show_span(node_lo, node_hi);
        if hi < node_lo || node_hi < lo {
            self.mark(node, "rejected"); // no overlap
            return 0;
        }
        if lo <= node_lo && node_hi <= hi {
            self.mark(node, "path"); // entirely inside: its sum is used whole
            return self.nodes.value(node);
        }
        self.mark(node, "active");
        let mid = (node_lo + node_hi) / 2;
        let left = self.sum(self.nodes.left(node).unwrap(), node_lo, mid, lo, hi);
        let right = self.sum(self.nodes.right(node).unwrap(), mid + 1, node_hi, lo, hi);
        left + right
    }

    fn add_version(&mut self, root: Node) {
        self.nodes.pointer(&format!("v{}", self.roots.len()), root);
        self.roots.push(root);
    }

    /// Show which of the positions a tree node stands for.
    fn show_span(&self, node_lo: i64, node_hi: i64) {
        self.values.range("node", node_lo, node_hi);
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
    let mut tree = PersistentSegmentTree::new(t, input["values"].as_i64_vec());
    for operation in input["operations"].as_array() {
        let a = operation[1].as_i64();
        let b = operation[2].as_i64();
        let c = operation[3].as_i64();
        match operation[0].as_str() {
            "update" => {
                tree.update(a as usize, b, c);
            }
            "sum" => {
                tree.range_sum(a as usize, b, c);
            }
            _ => {}
        }
    }
}
