//! A skew heap: a self-adjusting min-heap that merges along right spines and always swaps children.

use algoviz::prelude::*;

/// A min-heap of integers as a heap-ordered binary tree, with no balance information at all.
///
/// Merge walks down the right spines of the two heaps, as a leftist heap does, but instead of
/// checking which side is shorter it swaps the children of every node on the way. A long
/// right spine can appear, but merging along it swaps it over to the left, so a run of
/// operations costs O(log n) each on average. On screen, each right subtree is cut off while
/// it is merged, so the heaps waiting to be merged stand apart.
///
/// Heaps that may merge share one pool of nodes, which every method is handed.
struct SkewHeap {
    t: Tracer,
    name: String,
    pointer: String,
    root: Option<Node>,
    size: i64,
}

impl SkewHeap {
    /// `name` labels the numbers shown, and `pointer` the tag on the root.
    fn new(t: &Tracer, name: &str, pointer: &str) -> SkewHeap {
        SkewHeap { t: t.clone(), name: name.to_string(), pointer: pointer.to_string(), root: None, size: 0 }
    }

    /// A new key is a heap of one node: merge it in.
    fn insert(&mut self, nodes: &mut TracedNodes, key: i64) {
        let node = nodes.create(key);
        self.root = self.merge(nodes, self.root, Some(node));
        self.size += 1;
        self.show(nodes);
    }

    /// Remove the root, the smallest key, and merge its two subtrees.
    fn extract_min(&mut self, nodes: &mut TracedNodes) -> Option<i64> {
        let Some(top) = self.root else {
            self.t.note("The heap is empty: nothing to extract");
            return None;
        };
        let key = nodes.peek(top);
        self.t.set("extracted", key);
        let left = nodes.left(top);
        let right = nodes.right(top);
        nodes.free(top);
        self.root = self.merge(nodes, left, right);
        self.size -= 1;
        self.show(nodes);
        Some(key)
    }

    /// Take in every key of another heap, with one merge.
    fn unite(&mut self, nodes: &mut TracedNodes, other: &mut SkewHeap) {
        self.t.note(format!("Merge the two heaps, {} and {} keys, along their right spines", self.size, other.size));
        nodes.drop(&other.pointer);
        self.root = self.merge(nodes, self.root, other.root);
        self.size += other.size;
        other.root = None;
        other.size = 0;
        self.t.set(format!("size of {}", other.name), Json::Null);
        self.t.set(format!("right spine of {}", other.name), Json::Null);
        self.show(nodes);
    }

    /// Merge two heaps: the smaller root stays on top, its right subtree merges with the other heap, and the children swap.
    fn merge(&self, nodes: &mut TracedNodes, a: Option<Node>, b: Option<Node>) -> Option<Node> {
        let Some(mut a) = a else {
            return b;
        };
        let Some(mut b) = b else {
            return Some(a);
        };
        self.t.enter("merge", &[("a", nodes.peek(a).into()), ("b", nodes.peek(b).into())]);
        let a_key = nodes.value(a);
        let b_key = nodes.value(b);
        if b_key < a_key {
            std::mem::swap(&mut a, &mut b); // a is the root with the smaller key
        }
        let rest = nodes.right(a);
        if rest.is_some() {
            nodes.set_right(a, None); // cut the right subtree off: it merges with b
        }
        let merged = self.merge(nodes, rest, Some(b));
        let left = nodes.left(a);
        nodes.set_left(a, merged); // swap the children: the merged heap goes on the left,
        if let Some(left) = left {
            nodes.set_right(a, left); // and the old left subtree moves right
        }
        self.t.exit();
        Some(a)
    }

    /// Point at the root, and show the size and the length of the right spine.
    fn show(&self, nodes: &TracedNodes) {
        nodes.pointer(&self.pointer, self.root);
        let mut spine = 0;
        let mut node = self.root;
        while let Some(n) = node {
            spine += 1;
            node = nodes.right(n);
        }
        self.t.set(format!("size of {}", self.name), self.size);
        self.t.set(format!("right spine of {}", self.name), spine);
    }
}

pub fn run(input: &Json, t: &Tracer) {
    let mut nodes = t.nodes("heap", "tree");
    let two = input.contains("second");
    let mut heap = SkewHeap::new(t, if two { "H1" } else { "H" }, "root");
    for key in input["first"].as_array() {
        heap.insert(&mut nodes, key.as_i64());
    }
    let mut other = SkewHeap::new(t, "H2", "H2");
    if two {
        for key in input["second"].as_array() {
            other.insert(&mut nodes, key.as_i64());
        }
    }
    for operation in input["operations"].as_array() {
        match operation[0].as_str() {
            "insert" => heap.insert(&mut nodes, operation[1].as_i64()),
            "extract_min" => {
                heap.extract_min(&mut nodes);
            }
            "union" if two => heap.unite(&mut nodes, &mut other),
            _ => {}
        }
    }
}
