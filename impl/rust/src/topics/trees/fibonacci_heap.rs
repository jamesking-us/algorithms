//! A Fibonacci heap: a lazy min-heap that tidies up only when the minimum is taken out.

use std::collections::BTreeMap;

use algoviz::prelude::*;

/// A min-heap of distinct integers as a list of heap-ordered trees, the root list.
///
/// Insert only adds a one-node tree to the root list. Extract-min does the postponed work: it
/// consolidates the roots until no two have the same degree. Decrease-key cuts a node that has
/// become smaller than its parent and makes it a root; a parent that loses a second child is cut as
/// well, which keeps every tree bushy. A node that has lost one child is marked, and drawn black.
struct FibonacciHeap {
    t: Tracer,
    nodes: TracedNodes,
    head: Node,
    roots: Vec<Node>,
    min: Option<Node>,
    parent: Vec<Option<Node>>, // by node number
    marked: Vec<bool>,
    by_key: BTreeMap<i64, Node>, // to find the node an operation names
    size: i64,
}

impl FibonacciHeap {
    fn new(t: &Tracer, mut nodes: TracedNodes) -> FibonacciHeap {
        let head = nodes.create_labelled(0, "H");
        FibonacciHeap {
            t: t.clone(),
            nodes,
            head,
            roots: Vec::new(),
            min: None,
            parent: Vec::new(),
            marked: Vec::new(),
            by_key: BTreeMap::new(),
            size: 0,
        }
    }

    /// Add a one-node tree to the root list, and nothing more.
    fn insert(&mut self, key: i64) {
        let x = self.nodes.create(key);
        self.parent.resize(x.id() + 1, None);
        self.marked.resize(x.id() + 1, false);
        self.by_key.insert(key, x);
        self.roots.push(x);
        self.nodes.set_children(self.head, self.roots.clone());
        match self.min {
            None => self.set_min(Some(x)),
            Some(min) => {
                let x_key = self.nodes.value(x);
                let min_key = self.nodes.value(min);
                if x_key < min_key {
                    self.set_min(Some(x));
                }
            }
        }
        self.size += 1;
        self.show_size();
    }

    /// Take out the minimum root, make its children roots, then consolidate.
    fn extract_min(&mut self) {
        let Some(z) = self.min else {
            self.t.note("The heap is empty: nothing to extract");
            return;
        };
        let key = self.nodes.peek(z);
        self.t.set("extracted", key);
        self.by_key.remove(&key);
        let children = self.nodes.children(z).to_vec();
        self.nodes.set_children(z, Vec::new());
        for &child in &children {
            self.parent[child.id()] = None;
            self.unmark(child);
        }
        let at = self.roots.iter().position(|&root| root == z).unwrap();
        self.roots.splice(at..at + 1, children);
        self.nodes.set_children(self.head, self.roots.clone());
        self.nodes.free(z);
        self.size -= 1;
        if !self.roots.is_empty() {
            self.consolidate();
        } else {
            self.set_min(None);
        }
        self.show_size();
    }

    /// Lower a key. If it is now smaller than its parent's, cut it off and make it a root.
    fn decrease_key(&mut self, key: i64, smaller: i64) {
        let x = self.by_key.remove(&key).unwrap();
        self.by_key.insert(smaller, x);
        self.nodes.set_value(x, smaller);
        if let Some(p) = self.parent[x.id()] {
            let parent_key = self.nodes.value(p);
            if smaller < parent_key {
                self.t.note(format!("{smaller} is now smaller than its parent {parent_key}: cut it off"));
                self.cut(x, p);
                self.cascading_cut(p);
            } else {
                self.t.note(format!(
                    "{smaller} is not smaller than its parent {parent_key}: the order holds, nothing moves"
                ));
            }
        }
        let min_key = self.nodes.value(self.min.unwrap());
        if smaller < min_key {
            self.set_min(Some(x));
        }
        self.show_size();
    }

    fn show_size(&self) {
        self.t.set("size", self.size);
        self.t.set("roots", self.roots.len());
    }

    fn set_min(&mut self, x: Option<Node>) {
        self.min = x;
        self.nodes.pointer("min", x);
    }

    /// Link roots of equal degree until every degree occurs once. A[d] is the root of degree d seen so far.
    fn consolidate(&mut self) {
        self.t.note("Consolidate: link roots of the same degree until no two are left");
        let mut table: Vec<Option<Node>> = Vec::new();
        let snapshot = self.roots.clone();
        for w in snapshot {
            self.nodes.pointer("w", w);
            let mut x = w;
            let mut d = self.nodes.child_count(x);
            while d < table.len() && table[d].is_some() {
                let mut y = table[d].unwrap();
                let x_key = self.nodes.value(x);
                let y_key = self.nodes.value(y);
                if y_key < x_key {
                    std::mem::swap(&mut x, &mut y);
                }
                self.link(y, x);
                table[d] = None;
                self.nodes.drop(&format!("A[{d}]"));
                d += 1;
            }
            if table.len() <= d {
                table.resize(d + 1, None);
            }
            table[d] = Some(x);
            self.nodes.pointer(&format!("A[{d}]"), x);
        }
        self.nodes.drop("w");
        for (d, entry) in table.iter().enumerate() {
            if entry.is_some() {
                self.nodes.drop(&format!("A[{d}]"));
            }
        }
        // The new minimum is one of the few roots left.
        let mut best = self.roots[0];
        let mut best_key = self.nodes.value(best);
        for k in 1..self.roots.len() {
            let key = self.nodes.value(self.roots[k]);
            if key < best_key {
                best = self.roots[k];
                best_key = key;
            }
        }
        self.set_min(Some(best));
    }

    /// Root y, with the larger key, becomes the last child of root x.
    fn link(&mut self, y: Node, x: Node) {
        self.roots.retain(|&root| root != y);
        let mut children = self.nodes.children(x).to_vec();
        children.push(y);
        self.nodes.set_children(x, children);
        self.nodes.set_children(self.head, self.roots.clone());
        self.parent[y.id()] = Some(x);
        self.unmark(y);
    }

    /// Move x, with its subtree, from under p to the root list.
    fn cut(&mut self, x: Node, p: Node) {
        let rest: Vec<Node> = self.nodes.children(p).iter().copied().filter(|&child| child != x).collect();
        self.nodes.set_children(p, rest);
        self.roots.push(x);
        self.nodes.set_children(self.head, self.roots.clone());
        self.parent[x.id()] = None;
        self.unmark(x);
    }

    /// y has just lost a child. The first time, mark it; the second time, cut it too and go up.
    fn cascading_cut(&mut self, y: Node) {
        let Some(z) = self.parent[y.id()] else {
            return; // a root may lose any number of children
        };
        if !self.marked[y.id()] {
            self.marked[y.id()] = true;
            self.nodes.colour(y, "black");
            self.t.note(format!("{} has lost a child: mark it", self.nodes.peek(y)));
        } else {
            self.t.note(format!("{} was marked and has lost a second child: cut it too", self.nodes.peek(y)));
            self.cut(y, z);
            self.cascading_cut(z);
        }
    }

    fn unmark(&mut self, x: Node) {
        if self.marked[x.id()] {
            self.marked[x.id()] = false;
            self.nodes.colour(x, "");
        }
    }
}

pub fn run(input: &Json, t: &Tracer) {
    let nodes = t.nodes("heap", "tree");
    let mut heap = FibonacciHeap::new(t, nodes);
    for operation in input["operations"].as_array() {
        match operation[0].as_str() {
            "insert" => heap.insert(operation[1].as_i64()),
            "extract_min" => heap.extract_min(),
            "decrease" => heap.decrease_key(operation[1].as_i64(), operation[2].as_i64()),
            _ => {}
        }
    }
}
