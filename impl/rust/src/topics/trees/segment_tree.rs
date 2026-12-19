//! A segment tree: the sums of a hierarchy of ranges, so that any range can be summed, or a value changed, in O(log n).

use algoviz::prelude::*;

/// Range sums over an array of integers, with point updates.
///
/// The tree is stored in an array: the root is tree[0] and the children of tree[i] are
/// tree[2i+1] and tree[2i+2]. The last `leaves` cells are the leaves, and leaf k is values[k].
struct SegmentTree {
    t: Tracer,
    n: i64,
    leaves: i64,
    tree: TracedArray,
    values: TracedArray,
    marked: Vec<i64>, // tree nodes the last operation marked
    query_shown: bool,
}

impl SegmentTree {
    fn new(t: &Tracer, values: Vec<i64>) -> SegmentTree {
        let n = values.len() as i64;
        let leaves = leaves_for(n);
        let tree = t.array_with_layout("tree", vec![0; (2 * leaves - 1) as usize], "heap");
        let values = t.array("values", values);
        let mut segment_tree =
            SegmentTree { t: t.clone(), n, leaves, tree, values, marked: Vec::new(), query_shown: false };
        segment_tree.build();
        segment_tree
    }

    /// The sum of values[lo..hi], both ends included.
    fn range_sum(&mut self, lo: i64, hi: i64) -> i64 {
        self.clear_marks();
        self.values.range("query", lo, hi);
        self.query_shown = true;
        let total = self.sum(0, 0, self.leaves - 1, lo, hi);
        self.t.set("sum", total);
        total
    }

    /// Set values[index] and repair the sums on the path from its leaf up to the root.
    fn update(&mut self, index: i64, value: i64) {
        self.clear_marks();
        if self.query_shown {
            self.values.range("query", 0, -1);
            self.query_shown = false;
        }
        self.values.set(index, value);
        let mut node = self.leaves - 1 + index;
        let mut width = 1; // how many values the node stands for
        self.show_span(index, index);
        self.mark(node, "active");
        self.tree.set(node, value);
        while node > 0 {
            node = (node - 1) / 2;
            width *= 2;
            let node_lo = index - index % width;
            self.show_span(node_lo, node_lo + width - 1);
            self.mark(node, "active");
            let left = self.tree.get(2 * node + 1);
            let right = self.tree.get(2 * node + 2);
            self.tree.set(node, left + right);
        }
    }

    /// Copy the values into the leaves, then give every parent the sum of its two children.
    fn build(&mut self) {
        self.t.note("Build: copy the values into the leaves");
        let first_leaf = self.leaves - 1;
        for k in 0..self.n {
            let value = self.values.get(k);
            self.tree.set(first_leaf + k, value);
        }
        self.t.note("Then every parent, from the last one back to the root, gets the sum of its two children");
        let mut node = first_leaf - 1;
        while node >= 0 {
            let left = self.tree.get(2 * node + 1);
            let right = self.tree.get(2 * node + 2);
            self.tree.set(node, left + right);
            node -= 1;
        }
    }

    /// The sum of the part of values[lo..hi] that lies under a node. The node stands for values[node_lo..node_hi].
    fn sum(&mut self, node: i64, node_lo: i64, node_hi: i64, lo: i64, hi: i64) -> i64 {
        self.show_span(node_lo, node_hi);
        if hi < node_lo || node_hi < lo {
            self.mark(node, "rejected"); // no overlap: nothing under this node is wanted
            return 0;
        }
        if lo <= node_lo && node_hi <= hi {
            self.mark(node, "path"); // entirely inside the query: its sum is used whole
            return self.tree.get(node);
        }
        self.mark(node, "active"); // partly inside: ask both children
        let mid = (node_lo + node_hi) / 2;
        let left = self.sum(2 * node + 1, node_lo, mid, lo, hi);
        let right = self.sum(2 * node + 2, mid + 1, node_hi, lo, hi);
        left + right
    }

    /// Show which of the values a tree node stands for.
    fn show_span(&self, node_lo: i64, node_hi: i64) {
        self.values.range("node", node_lo, node_hi.min(self.n - 1));
    }

    fn mark(&mut self, node: i64, state: &str) {
        self.tree.mark(node, state);
        self.marked.push(node);
    }

    /// Remove the marks the previous operation left on the tree.
    fn clear_marks(&mut self) {
        for &node in &self.marked {
            self.tree.mark(node, "idle");
        }
        self.marked.clear();
    }
}

/// The smallest power of two that is at least n, so that all the leaves are on the bottom level.
fn leaves_for(n: i64) -> i64 {
    let mut leaves = 1;
    while leaves < n {
        leaves *= 2;
    }
    leaves
}

fn apply(tree: &mut SegmentTree, operation: &Json) {
    match operation[0].as_str() {
        "range_sum" => {
            tree.range_sum(operation[1].as_i64(), operation[2].as_i64());
        }
        "update" => tree.update(operation[1].as_i64(), operation[2].as_i64()),
        _ => {}
    }
}

pub fn run(input: &Json, t: &Tracer) {
    let mut tree = SegmentTree::new(t, input["values"].as_i64_vec());
    for operation in input["operations"].as_array() {
        apply(&mut tree, operation);
    }
}
