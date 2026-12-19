//! Lowest common ancestor by binary lifting: a table of every node's 1st, 2nd, 4th, 8th... ancestor lets two nodes climb to where their paths meet in O(log n) jumps.

use algoviz::prelude::*;

/// The number of rows: jumps of 1, 2, ..., 2^(levels - 1) add up to at least n - 1, the deepest depth.
fn levels_for(n: usize) -> usize {
    let mut levels = 1;
    while (1 << levels) < n {
        levels += 1;
    }
    levels
}

fn row_labels(levels: usize) -> Vec<String> {
    (0..levels).map(|k| format!("{} up", 1 << k)).collect()
}

fn node_labels(tree: &TracedGraph) -> Vec<String> {
    (0..tree.size()).map(|v| tree.label(v).to_string()).collect()
}

/// Answers lowest-common-ancestor queries on a rooted tree.
///
/// up[k][v] is the ancestor 2^k levels above v. The root counts as its own parent, so a
/// jump past the top stops at the root. Each row follows from the row above:
/// up[k][v] = up[k - 1][up[k - 1][v]], two jumps of half the length.
struct BinaryLifting {
    t: Tracer,
    tree: TracedGraph,
    n: usize,
    levels: usize,
    up: TracedGrid,
    depth: Vec<i64>,
    marked: Vec<usize>, // nodes the last query marked
}

impl BinaryLifting {
    fn new(t: &Tracer, tree: TracedGraph, root: usize) -> BinaryLifting {
        let n = tree.size();
        let levels = levels_for(n);
        let up = t.table("up", &row_labels(levels), &node_labels(&tree));
        let mut lifting = BinaryLifting { t: t.clone(), tree, n, levels, up, depth: vec![0; n], marked: Vec::new() };
        lifting.parents(root);
        lifting.fill();
        lifting
    }

    /// The deepest node that is an ancestor of both a and b (a node counts as its own ancestor).
    fn lca(&mut self, mut a: usize, mut b: usize) -> usize {
        for &node in &self.marked {
            self.tree.mark_node(node, "idle");
        }
        self.marked.clear();
        self.t.note(format!("Lowest common ancestor of {} and {}", self.tree.label(a), self.tree.label(b)));
        self.mark(a, "active");
        self.mark(b, "active");
        if self.depth(a) < self.depth(b) {
            std::mem::swap(&mut a, &mut b); // let a be the deeper one
        }
        let diff = self.depth(a) - self.depth(b);
        if diff > 0 {
            self.t.note(format!(
                "{} is {diff} levels deeper: lift it by the powers of two that add up to {diff}",
                self.tree.label(a)
            ));
        }
        for k in 0..self.levels {
            if (diff >> k) & 1 != 0 {
                let above = self.up.get(k, a) as usize;
                self.climb(a, above);
                a = above;
            }
        }
        if a == b {
            self.t.note("They meet: one node was an ancestor of the other");
        } else {
            self.t.note(
                "Same depth, different nodes: lift both by each power of two, largest first, unless they would meet",
            );
            for k in (0..self.levels).rev() {
                let above_a = self.up.get(k, a) as usize;
                let above_b = self.up.get(k, b) as usize;
                if above_a != above_b {
                    // still below the meeting point: take the jump
                    self.climb(a, above_a);
                    self.climb(b, above_b);
                    a = above_a;
                    b = above_b;
                }
            }
            let parent = self.up.get(0, a) as usize; // a and b are now children of the answer
            self.mark(a, "visited");
            self.mark(b, "visited");
            a = parent;
        }
        self.mark(a, "path");
        self.t.set("lca", self.tree.label(a));
        a
    }

    /// Breadth-first from the root: every node's depth (beside it) and parent (row 1 up).
    fn parents(&mut self, root: usize) {
        self.t.note("Breadth-first from the root: the depth of each node, and its parent in row 1 up");
        let mut queue = self.t.queue_of::<usize>("queue", "tree");
        let mut seen = vec![false; self.n];
        seen[root] = true;
        self.tree.set_value(root, 0);
        self.up.set(0, root, root); // the root is its own parent
        queue.push(root);
        while !queue.is_empty() {
            let u = queue.pop();
            for v in self.tree.neighbors(u) {
                if !seen[v] {
                    seen[v] = true;
                    self.depth[v] = self.depth(u) + 1;
                    self.tree.set_value(v, self.depth(v));
                    self.up.set(0, v, u);
                    queue.push(v);
                }
            }
        }
    }

    /// Row k from row k - 1: going up 2^k is going up 2^(k-1) twice.
    fn fill(&mut self) {
        for k in 1..self.levels {
            self.t.note(format!("Row {} up: {} up, then {} up again from there", 1 << k, 1 << (k - 1), 1 << (k - 1)));
            for v in 0..self.n {
                let halfway = self.up.get(k - 1, v);
                let above = self.up.get(k - 1, halfway);
                self.up.set(k, v, above);
            }
        }
    }

    fn depth(&self, v: usize) -> i64 {
        self.depth[v]
    }

    /// Show a climber leaving one node for another.
    fn climb(&mut self, old_node: usize, new_node: usize) {
        self.mark(old_node, "visited");
        self.mark(new_node, "active");
    }

    fn mark(&mut self, node: usize, state: &str) {
        self.tree.mark_node(node, state);
        if !self.marked.contains(&node) {
            self.marked.push(node);
        }
    }
}

pub fn run(input: &Json, t: &Tracer) {
    let tree = t.graph("tree", &input["tree"]);
    let mut lifting = BinaryLifting::new(t, tree, input["root"].as_usize());
    for query in input["queries"].as_array() {
        lifting.lca(query[0].as_usize(), query[1].as_usize());
    }
}
