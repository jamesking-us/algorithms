//! Edmonds' blossom algorithm: a largest matching in any graph, shrinking odd cycles so that augmenting paths can be found.

use algoviz::prelude::*;

/// An undirected graph and a matching in it, grown one augmenting path at a time.
///
/// A search from a free root builds a tree of alternating paths. Even nodes are an even number of
/// steps from the root (the root itself, and nodes reached along a matched edge); odd nodes are
/// reached along an unmatched edge. An edge between two even nodes closes an odd cycle, a blossom:
/// every node on it can be reached with an even number of steps one way round or the other, so the
/// whole cycle is treated as one even node, its base. `base[v]` is the base of the outermost blossom
/// holding v, and `parent` remembers how to walk round it when the path is finally flipped.
struct Blossom<'a> {
    g: &'a TracedGraph,
    t: &'a Tracer,
    matched: Vec<Option<usize>>, // each node's partner, or None if it is free
    parent: Vec<Option<usize>>,  // an odd node's predecessor on the alternating path back to the root
    base: Vec<usize>,
    even: Vec<bool>,
    in_blossom: Vec<bool>,
    root: Option<usize>,
    queue: TracedQueue<usize>,
    node_shown: Vec<&'static str>,
    edge_shown: Vec<Vec<&'static str>>,
}

impl<'a> Blossom<'a> {
    fn new(g: &'a TracedGraph, t: &'a Tracer) -> Blossom<'a> {
        let n = g.size();
        Blossom {
            g,
            t,
            matched: vec![None; n],
            parent: vec![None; n],
            base: (0..n).collect(),
            even: vec![false; n],
            in_blossom: vec![false; n],
            root: None,
            queue: t.queue_of("queue", "g"),
            node_shown: vec!["idle"; n],
            edge_shown: vec![vec!["idle"; n]; n],
        }
    }

    /// Start from the given matched pairs and search from every free node. Returns the number of pairs.
    fn grow(&mut self, start: &[Vec<usize>]) -> usize {
        for pair in start {
            self.matched[pair[0]] = Some(pair[1]);
            self.matched[pair[1]] = Some(pair[0]);
            self.paint_edge(pair[0], pair[1], "path");
        }
        for v in 0..self.g.size() {
            self.paint(v);
        }
        let mut pairs = start.len();
        self.t.set("pairs", pairs);
        for root in 0..self.g.size() {
            if self.matched[root].is_none() {
                if let Some(end) = self.find_path(root) {
                    self.augment(end);
                    pairs += 1;
                    self.t.set("pairs", pairs);
                } else {
                    self.t.note(format!("No augmenting path starts at {}: it stays free", self.g.label(root)));
                }
                self.reset();
            }
        }
        pairs
    }

    // -- what the picture shows ---------------------------------------------------------------

    /// Mark node v by its role in the search, if that changed.
    fn paint(&mut self, v: usize) {
        let state = if Some(v) == self.root {
            "pivot"
        } else if self.in_blossom[v] {
            "target"
        } else if self.even[v] {
            "frontier"
        } else if self.parent[v].is_some() {
            "visited"
        } else if self.matched[v].is_some() {
            "path"
        } else {
            "idle"
        };
        if self.node_shown[v] != state {
            self.node_shown[v] = state;
            self.g.mark_node(v, state);
        }
    }

    fn paint_edge(&mut self, u: usize, v: usize, state: &'static str) {
        if self.edge_shown[u][v] != state {
            self.edge_shown[u][v] = state;
            self.edge_shown[v][u] = state;
            self.g.mark_edge(u, v, state);
        }
    }

    fn names(&self, nodes: &[usize]) -> String {
        let mut text = String::new();
        for (i, &v) in nodes.iter().enumerate() {
            text += if i > 0 { " " } else { "" };
            text += self.g.label(v);
        }
        text
    }

    // -- the search ---------------------------------------------------------------------------

    /// The base where the tree paths from two even nodes back to the root first meet.
    fn common_base(&self, mut a: usize, mut b: usize) -> usize {
        let mut seen = vec![false; self.g.size()];
        loop {
            a = self.base[a];
            seen[a] = true;
            let Some(partner) = self.matched[a] else {
                break; // a is the root
            };
            a = self.parent[partner].unwrap();
        }
        loop {
            b = self.base[b];
            if seen[b] {
                return b;
            }
            b = self.parent[self.matched[b].unwrap()].unwrap();
        }
    }

    /// Walk from even node v up to the base `top`, flagging the blossoms passed.
    ///
    /// Each odd node on the way gets `child` as its new parent, so that later a path can leave it
    /// in the other direction round the cycle.
    fn mark_cycle(&mut self, mut v: usize, top: usize, mut child: usize, cycle: &mut [bool]) {
        while self.base[v] != top {
            let partner = self.matched[v].unwrap();
            cycle[self.base[v]] = true;
            cycle[self.base[partner]] = true;
            self.parent[v] = Some(child);
            child = partner;
            v = self.parent[partner].unwrap();
        }
    }

    /// Edge v-w joins two even nodes: shrink the odd cycle it closes into one blossom.
    fn shrink(&mut self, v: usize, w: usize) {
        let n = self.g.size();
        let top = self.common_base(v, w);
        let mut cycle = vec![false; n];
        self.mark_cycle(v, top, w, &mut cycle);
        self.mark_cycle(w, top, v, &mut cycle);
        self.paint_edge(v, w, "target");
        for i in 0..n {
            if cycle[self.base[i]] {
                self.base[i] = top;
                if !self.even[i] {
                    self.even[i] = true; // an odd node of the blossom can now be left by an unmatched edge
                    self.queue.push(i);
                }
            }
        }
        let mut members = Vec::new();
        for i in 0..n {
            if self.base[i] == top {
                members.push(i);
            }
        }
        for &i in &members {
            self.in_blossom[i] = true;
            self.paint(i);
        }
        self.t.note(format!(
            "Odd cycle: blossom {} shrinks into its base {}, an even node",
            self.names(&members),
            self.g.label(top)
        ));
    }

    /// Search from a free root. Returns the free node an augmenting path reaches, or None.
    fn find_path(&mut self, root: usize) -> Option<usize> {
        self.root = Some(root);
        self.even[root] = true;
        self.paint(root);
        self.queue.push(root);
        while !self.queue.is_empty() {
            let v = self.queue.pop();
            self.g.mark_node(v, "active");
            self.node_shown[v] = "active";
            for w in self.g.neighbors(v) {
                if self.base[v] == self.base[w] || self.matched[v] == Some(w) {
                    continue; // inside one blossom, or the matched edge already in the tree
                }
                if w == root || self.matched[w].is_some_and(|m| self.parent[m].is_some()) {
                    self.shrink(v, w); // w is even too
                } else if self.parent[w].is_none() {
                    self.parent[w] = Some(v);
                    self.paint_edge(v, w, "tree");
                    self.paint(w);
                    let Some(partner) = self.matched[w] else {
                        while !self.queue.is_empty() {
                            self.queue.pop();
                        }
                        return Some(w);
                    };
                    self.even[partner] = true;
                    self.paint(partner);
                    self.queue.push(partner);
                }
            }
            self.paint(v);
        }
        None
    }

    /// Flip every edge on the path from the root to the free node `end`.
    fn augment(&mut self, end: usize) {
        let mut path = Vec::new();
        let mut v = Some(end);
        while let Some(x) = v {
            let previous = self.parent[x].unwrap();
            path.push(x);
            path.push(previous);
            v = self.matched[previous];
        }
        self.t.note(format!("Augmenting path {}: every edge on it changes sides", self.names(&path)));
        let mut v = Some(end);
        while let Some(x) = v {
            let previous = self.parent[x].unwrap();
            let after = self.matched[previous];
            if let Some(a) = after {
                self.paint_edge(previous, a, "idle");
            }
            self.matched[x] = Some(previous);
            self.matched[previous] = Some(x);
            self.paint_edge(x, previous, "path");
            v = after;
        }
    }

    /// Forget the search: only the matching stays on screen.
    fn reset(&mut self) {
        let n = self.g.size();
        self.root = None;
        for v in 0..n {
            self.parent[v] = None;
            self.base[v] = v;
            self.even[v] = false;
            self.in_blossom[v] = false;
        }
        for v in 0..n {
            self.paint(v);
        }
        for e in self.g.edges() {
            self.paint_edge(e.u, e.v, if self.matched[e.u] == Some(e.v) { "path" } else { "idle" });
        }
    }
}

/// Return each node's partner in a largest matching (None if it has none), starting from the pairs given.
fn maximum_matching(g: &TracedGraph, t: &Tracer, start: &[Vec<usize>]) -> Vec<Option<usize>> {
    let mut blossom = Blossom::new(g, t);
    blossom.grow(start);
    blossom.matched
}

pub fn run(input: &Json, t: &Tracer) {
    t.legend("pivot", "Root");
    t.legend("frontier", "Even");
    t.legend("visited", "Odd");
    t.legend("target", "Blossom");
    t.legend("path", "Matched");
    let g = t.graph("g", &input["graph"]);
    let mut start = Vec::new();
    for pair in input["matching"].as_array() {
        start.push(pair.as_array().iter().map(|x| x.as_usize()).collect::<Vec<usize>>());
    }
    maximum_matching(&g, t, &start);
}
