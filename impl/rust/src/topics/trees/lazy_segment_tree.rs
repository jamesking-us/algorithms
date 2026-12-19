//! A segment tree with lazy propagation: add a number to every value in a range, or sum any range, in O(log n).

use algoviz::prelude::*;

/// Range sums over an array of integers, with range additions.
///
/// Each node stands for a stretch values[lo..hi] and holds its sum. A node above the leaves
/// may also hold a pending addition, its tag (shown beside it): an amount already added to
/// every value of the stretch, and so to the node's sum, but not yet to the sums below it.
/// Before anything goes below a tagged node, the tag is pushed down to its two children.
struct LazySegmentTree {
    t: Tracer,
    n: i64,
    values: TracedArray,
    nodes: TracedNodes,
    root: Option<Node>,
    pending: Vec<i64>, // the tag of each node, by node id
    marked: Vec<Node>, // nodes the last operation marked
}

impl LazySegmentTree {
    fn new(t: &Tracer, values: Vec<i64>) -> LazySegmentTree {
        let n = values.len() as i64;
        let values = t.array("values", values);
        let nodes = t.nodes("tree", "tree");
        let mut tree =
            LazySegmentTree { t: t.clone(), n, values, nodes, root: None, pending: Vec::new(), marked: Vec::new() };
        t.note("Build: each node gets the sum of its stretch, from its two children");
        let root = tree.build(0, n - 1);
        tree.root = Some(root);
        tree.nodes.pointer("root", root);
        t.note("From here on, values keeps the starting values: additions are recorded only in the tree");
        tree
    }

    /// Add delta to every one of values[lo..hi].
    fn range_add(&mut self, lo: i64, hi: i64, delta: i64) {
        self.start(lo, hi);
        self.t.note(format!("Add {delta} to every value from {lo} to {hi}"));
        self.add(self.root.unwrap(), 0, self.n - 1, lo, hi, delta);
    }

    /// The sum of values[lo..hi], both ends included, with every addition so far.
    fn range_sum(&mut self, lo: i64, hi: i64) -> i64 {
        self.start(lo, hi);
        let total = self.sum(self.root.unwrap(), 0, self.n - 1, lo, hi);
        self.t.set("sum", total);
        total
    }

    /// The subtree for values[lo..hi].
    fn build(&mut self, lo: i64, hi: i64) -> Node {
        if lo == hi {
            let value = self.values.get(lo);
            return self.create(value);
        }
        let node = self.create(0);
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

    fn add(&mut self, node: Node, node_lo: i64, node_hi: i64, lo: i64, hi: i64, delta: i64) {
        self.show_span(node_lo, node_hi);
        if hi < node_lo || node_hi < lo {
            self.mark(node, "rejected"); // no overlap: nothing here changes
            return;
        }
        if lo <= node_lo && node_hi <= hi {
            self.mark(node, "path"); // entirely inside: change the sum, leave a tag for the children, stop
            self.apply(node, node_lo, node_hi, delta);
            return;
        }
        self.mark(node, "active"); // partly inside: the children must be right before they are changed
        self.push_down(node, node_lo, node_hi);
        let mid = (node_lo + node_hi) / 2;
        let left = self.nodes.left(node).unwrap();
        let right = self.nodes.right(node).unwrap();
        self.add(left, node_lo, mid, lo, hi, delta);
        self.add(right, mid + 1, node_hi, lo, hi, delta);
        let left_sum = self.nodes.value(left);
        let right_sum = self.nodes.value(right);
        self.nodes.set_value(node, left_sum + right_sum);
    }

    fn sum(&mut self, node: Node, node_lo: i64, node_hi: i64, lo: i64, hi: i64) -> i64 {
        self.show_span(node_lo, node_hi);
        if hi < node_lo || node_hi < lo {
            self.mark(node, "rejected");
            return 0;
        }
        if lo <= node_lo && node_hi <= hi {
            self.mark(node, "path"); // its sum already includes its own tag and every tag above it
            return self.nodes.value(node);
        }
        self.mark(node, "active");
        self.push_down(node, node_lo, node_hi);
        let mid = (node_lo + node_hi) / 2;
        let left = self.sum(self.nodes.left(node).unwrap(), node_lo, mid, lo, hi);
        let right = self.sum(self.nodes.right(node).unwrap(), mid + 1, node_hi, lo, hi);
        left + right
    }

    /// Add delta to every value under the node: its sum grows by delta per value, and the children are owed delta.
    fn apply(&mut self, node: Node, node_lo: i64, node_hi: i64, delta: i64) {
        let old = self.nodes.value(node);
        self.nodes.set_value(node, old + delta * (node_hi - node_lo + 1));
        if node_lo < node_hi {
            self.set_pending(node, self.pending[node.id()] + delta);
        }
    }

    /// Hand the node's tag to its two children, so that their sums are right.
    fn push_down(&mut self, node: Node, node_lo: i64, node_hi: i64) {
        let tag = self.pending[node.id()];
        if tag == 0 {
            return;
        }
        self.t.note(format!("Push the tag {} down to both children before going below", tag_text(tag)));
        let mid = (node_lo + node_hi) / 2;
        self.apply(self.nodes.left(node).unwrap(), node_lo, mid, tag);
        self.apply(self.nodes.right(node).unwrap(), mid + 1, node_hi, tag);
        self.set_pending(node, 0);
    }

    fn set_pending(&mut self, node: Node, tag: i64) {
        self.pending[node.id()] = tag;
        self.nodes.note(node, tag_text(tag));
    }

    fn create(&mut self, value: i64) -> Node {
        self.pending.push(0);
        self.nodes.create(value)
    }

    /// Clear the previous operation's marks and show the new range.
    fn start(&mut self, lo: i64, hi: i64) {
        for &node in &self.marked {
            self.nodes.mark(node, "idle");
        }
        self.marked.clear();
        self.values.range("query", lo, hi);
    }

    /// Show which of the values a tree node stands for.
    fn show_span(&self, node_lo: i64, node_hi: i64) {
        self.values.range("node", node_lo, node_hi);
    }

    fn mark(&mut self, node: Node, state: &str) {
        self.nodes.mark(node, state);
        self.marked.push(node);
    }
}

/// +3 or -2, or nothing for no tag.
fn tag_text(tag: i64) -> String {
    if tag == 0 {
        return String::new();
    }
    if tag > 0 { format!("+{tag}") } else { tag.to_string() }
}

pub fn run(input: &Json, t: &Tracer) {
    let mut tree = LazySegmentTree::new(t, input["values"].as_i64_vec());
    for operation in input["operations"].as_array() {
        let lo = operation[1].as_i64();
        let hi = operation[2].as_i64();
        match operation[0].as_str() {
            "add" => tree.range_add(lo, hi, operation[3].as_i64()),
            "sum" => {
                tree.range_sum(lo, hi);
            }
            _ => {}
        }
    }
}
