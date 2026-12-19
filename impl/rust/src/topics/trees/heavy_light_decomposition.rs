//! Heavy-light decomposition: cut a tree into chains so that any path crosses only O(log n) of them, and lay each chain out as one stretch of an array.

use algoviz::prelude::*;

const NONE: i64 = -1;

/// Path sums on a rooted tree whose nodes carry values.
///
/// Every node's heavy child is the child with the largest subtree; the edge to it is heavy and
/// the edges to its other children are light. Heavy edges join into chains. The chains are laid
/// out one after another in `base`, each from its top node down, so every chain, and every
/// stretch of one, is a contiguous range. Going down a light edge at least halves the subtree,
/// so a path from any node to the root crosses at most log2(n) light edges.
struct HeavyLight {
    t: Tracer,
    tree: TracedGraph,
    values: TracedArray,
    n: usize,
    parent: Vec<i64>,
    depth: Vec<i64>,
    size: Vec<i64>,
    heavy: Vec<i64>,
    children: Vec<Vec<usize>>,
    head: Vec<usize>,    // the top node of each node's chain
    pos: Vec<usize>,     // each node's position in base
    node_at: Vec<usize>, // the node at each position of base
    base: TracedArray,
    prefix: TracedArray,
    next_pos: usize,
    marked: Vec<usize>, // nodes the last query marked
}

impl HeavyLight {
    fn new(t: &Tracer, tree: TracedGraph, root: usize, values: TracedArray) -> HeavyLight {
        let n = tree.size();
        let base = t.array("base", vec![0; n]);
        let prefix = t.array("prefix", vec![0; n + 1]);
        let mut decomposition = HeavyLight {
            t: t.clone(),
            tree,
            values,
            n,
            parent: vec![NONE; n],
            depth: vec![0; n],
            size: vec![0; n],
            heavy: vec![NONE; n],
            children: vec![Vec::new(); n],
            head: vec![0; n],
            pos: vec![0; n],
            node_at: vec![0; n],
            base,
            prefix,
            next_pos: 0,
            marked: Vec::new(),
        };
        t.legend("tree", "Heavy edge");
        t.legend("pivot", "Chain head");
        t.note("Depth-first: the size of every subtree (beside each node), and each node's heavy child");
        decomposition.sizes(root);
        t.note("Lay out the chains: follow heavy edges first, so a chain fills consecutive positions (now beside each node)");
        decomposition.tree.mark_node(root, "pivot");
        decomposition.decompose(root, root);
        decomposition.prefix_sums();
        decomposition
    }

    /// The sum of the values on the path from u to v: one chain segment at a time.
    fn path_sum(&mut self, mut u: usize, mut v: usize) -> i64 {
        for &node in &self.marked {
            self.tree.mark_node(node, if self.head[node] == node { "pivot" } else { "idle" });
        }
        self.marked.clear();
        self.t.note(format!("Path from {} to {}", self.tree.label(u), self.tree.label(v)));
        self.mark(u, "target");
        self.mark(v, "target");
        let mut total = 0;
        let mut segments = 0;
        while self.head[u] != self.head[v] {
            // The node whose chain head is deeper climbs: its whole stretch up to that head is on the path.
            if self.depth[self.head[u]] < self.depth[self.head[v]] {
                std::mem::swap(&mut u, &mut v);
            }
            let top = self.head[u];
            total += self.segment(self.pos[top], self.pos[u]);
            segments += 1;
            self.t.set("segments", segments);
            u = self.parent[top] as usize; // cross the light edge above the chain
        }
        if self.depth[u] > self.depth[v] {
            std::mem::swap(&mut u, &mut v);
        }
        self.t.note("Both ends are on one chain now: one last stretch");
        total += self.segment(self.pos[u], self.pos[v]);
        segments += 1;
        self.t.set("segments", segments);
        self.t.set("sum", total);
        self.base.range("segment", 0, -1);
        total
    }

    /// The size of u's subtree, and its heavy child: the child with the largest subtree (the first, on a tie).
    fn sizes(&mut self, u: usize) {
        self.size[u] = 1;
        for v in self.tree.neighbors(u) {
            if v as i64 == self.parent[u] {
                continue;
            }
            self.parent[v] = u as i64;
            self.depth[v] = self.depth[u] + 1;
            self.children[u].push(v);
            self.sizes(v);
            self.size[u] += self.size[v];
            if self.heavy[u] == NONE || self.size[v] > self.size[self.heavy[u] as usize] {
                self.heavy[u] = v as i64;
            }
        }
        self.tree.set_value(u, self.size[u]);
    }

    /// Give u the next position, continue its chain down the heavy edge, then start a new chain at each light child.
    fn decompose(&mut self, u: usize, head: usize) {
        self.head[u] = head;
        self.pos[u] = self.next_pos;
        self.node_at[self.next_pos] = u;
        self.next_pos += 1;
        self.tree.set_value(u, self.pos[u]);
        let value = self.values.get(u);
        self.base.set(self.pos[u], value);
        if self.heavy[u] != NONE {
            let heavy = self.heavy[u] as usize;
            self.tree.mark_edge(u, heavy, "tree");
            self.decompose(heavy, head);
        }
        for v in self.children[u].clone() {
            if v as i64 != self.heavy[u] {
                self.tree.mark_node(v, "pivot"); // a light child starts a chain of its own
                self.decompose(v, v);
            }
        }
    }

    /// prefix[i] is the sum of base[0..i-1], so any stretch of base sums with two reads.
    fn prefix_sums(&mut self) {
        self.t.note("Prefix sums over base: the sum of base[l..r] is prefix[r + 1] - prefix[l]");
        let mut running = 0;
        for i in 0..self.n {
            running += self.base.get(i);
            self.prefix.set(i + 1, running);
        }
    }

    /// The sum of base[lo..hi], a stretch of one chain, from two prefix sums.
    fn segment(&mut self, lo: usize, hi: usize) -> i64 {
        self.base.range("segment", lo, hi);
        for i in lo..=hi {
            self.mark(self.node_at[i], "path");
        }
        let upper = self.prefix.get(hi + 1);
        let lower = self.prefix.get(lo);
        upper - lower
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
    let values = t.array("values", input["values"].as_i64_vec());
    let mut decomposition = HeavyLight::new(t, tree, input["root"].as_usize(), values);
    for query in input["queries"].as_array() {
        decomposition.path_sum(query[0].as_usize(), query[1].as_usize());
    }
}
