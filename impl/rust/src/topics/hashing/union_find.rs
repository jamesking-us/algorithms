//! Disjoint sets (union-find): a forest in which each tree is one set, named by its root.

use algoviz::prelude::*;

struct UnionFind {
    t: Tracer,
    nodes: TracedNodes,
    by_size: bool,
    compress: bool,
    elements: Vec<Node>,
    sizes: Vec<usize>, // elements in the tree under each root; stale for other nodes
}

impl UnionFind {
    /// Elements 0..count-1, each alone in its own set. The flags switch the optimisations.
    fn new(t: &Tracer, count: usize, by_size: bool, compress: bool) -> UnionFind {
        let mut sets = UnionFind {
            t: t.clone(),
            nodes: t.nodes("sets", "tree"),
            by_size,
            compress,
            elements: Vec::new(),
            sizes: Vec::new(),
        };
        for x in 0..count {
            let node = sets.nodes.create(x);
            sets.elements.push(node);
            sets.sizes.push(1);
        }
        sets
    }

    /// The root of the tree that holds x. Two elements are in one set if their roots match.
    fn find(&mut self, x: usize) -> usize {
        let mut cur = self.elements[x];
        self.nodes.pointer("cur", cur);
        while let Some(parent) = self.nodes.parent(cur) {
            cur = parent;
            self.nodes.pointer("cur", cur);
        }
        let root = cur;
        if self.compress {
            // Path compression: point every node that was passed straight at the root.
            let mut node = self.elements[x];
            while node != root && self.nodes.parent(node) != Some(root) {
                let above = self.nodes.parent(node).unwrap();
                self.nodes.set_parent(node, root);
                node = above;
            }
        }
        self.nodes.drop("cur");
        self.nodes.peek(root) as usize
    }

    /// Merge the sets that hold a and b. Returns false if they were already one set.
    fn union(&mut self, a: usize, b: usize) -> bool {
        let root_a = self.find(a);
        let root_b = self.find(b);
        if root_a == root_b {
            self.t.note(format!("{a} and {b} have the same root: they are already in one set"));
            return false;
        }
        let mut small = root_a; // without union by size, a's tree always goes under b's
        let mut large = root_b;
        if self.by_size {
            if self.sizes[root_a] > self.sizes[root_b] {
                small = root_b;
                large = root_a;
            }
            self.t.note(format!(
                "Union by size: root {small} (size {}) goes under root {large} (size {})",
                self.sizes[small], self.sizes[large]
            ));
        }
        self.nodes.set_parent(self.elements[small], self.elements[large]);
        self.sizes[large] += self.sizes[small];
        true
    }
}

pub fn run(input: &Json, t: &Tracer) {
    let count = input["size"].as_usize();
    let mut sets = UnionFind::new(t, count, input["union_by_size"].as_bool(), input["path_compression"].as_bool());
    for operation in input["operations"].as_array() {
        let a = operation[1].as_usize();
        match operation[0].as_str() {
            "union" => {
                let b = operation[2].as_usize();
                t.note(format!("Union {a} and {b}"));
                sets.union(a, b);
            }
            "find" => {
                t.note(format!("Find {a}"));
                sets.find(a);
            }
            _ => {}
        }
    }
}
