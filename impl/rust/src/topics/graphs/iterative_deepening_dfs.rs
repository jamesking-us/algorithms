//! Iterative deepening depth-first search: depth-limited searches with limits 0, 1, 2, ... until one finds the target.

use algoviz::prelude::*;

/// Depth-limited searches from one source. Each remembers only the path it is on.
struct Deepening<'a> {
    total: i64,
    path: Vec<usize>, // filled in backwards once the target is found
    cut_off: bool,
    g: &'a TracedGraph,
    t: &'a Tracer,
    target: usize,
    beyond: Vec<Vec<usize>>,
    on_path: Vec<bool>,
    visits: Vec<i64>,    // how often each node has been visited, over all rounds
    touched: Vec<usize>, // the nodes marked in this round
}

impl<'a> Deepening<'a> {
    fn new(g: &'a TracedGraph, t: &'a Tracer, target: usize) -> Deepening<'a> {
        let mut beyond: Vec<Vec<usize>> = vec![Vec::new(); g.size()];
        for edge in g.edges() {
            // untraced: is there anything past a node?
            beyond[edge.u].push(edge.v);
            if !g.directed() {
                beyond[edge.v].push(edge.u);
            }
        }
        Deepening {
            total: 0,
            path: Vec::new(),
            cut_off: false,
            g,
            t,
            target,
            beyond,
            on_path: vec![false; g.size()],
            visits: vec![0; g.size()],
            touched: Vec::new(),
        }
    }

    /// Depth-first search from u that goes at most `budget` more edges and never revisits its own path.
    /// Returns whether it reached the target. Sets cut_off if it stopped at a node with more beyond it.
    fn search(&mut self, u: usize, budget: i64) -> bool {
        let g = self.g;
        self.t.enter("search", &[("node", g.label(u).into()), ("budget", budget.into())]);
        self.visits[u] += 1;
        self.total += 1;
        g.set_value(u, self.visits[u]);
        if u == self.target {
            self.path.push(u);
            self.t.exit();
            return true;
        }
        self.touched.push(u);
        if budget == 0 {
            let more = self.beyond[u].iter().any(|&v| !self.on_path[v]);
            if more {
                self.cut_off = true; // the limit stopped us here: a deeper round may find more
                g.mark_node(u, "frontier");
            } else {
                g.mark_node(u, "visited");
            }
            self.t.exit();
            return false;
        }

        g.mark_node(u, "active");
        self.on_path[u] = true;
        for v in g.neighbors(u) {
            if !self.on_path[v] {
                g.mark_edge(u, v, "tree");
                if self.search(v, budget - 1) {
                    self.path.push(u);
                    self.t.exit();
                    return true;
                }
                g.mark_edge(u, v, "idle");
            }
        }
        self.on_path[u] = false;
        g.mark_node(u, "visited");
        self.t.exit();
        false
    }

    /// Forget this round's marks before the next round starts again from the source.
    fn clear(&mut self) {
        for &u in &self.touched {
            self.g.mark_node(u, "idle");
        }
        self.touched.clear();
    }
}

/// Return a fewest-edges path from source to target (empty if there is none) and the number of nodes visited.
fn iterative_deepening(g: &TracedGraph, t: &Tracer, source: usize, target: usize) -> (Vec<usize>, i64) {
    let mut search = Deepening::new(g, t, target);
    g.mark_node(target, "target");
    let mut limit = 0;
    loop {
        t.set("limit", limit);
        let before = search.total;
        search.cut_off = false;
        let found = search.search(source, limit);
        t.set("visited this round", search.total - before);
        t.set("visited in all", search.total);
        if found {
            let path: Vec<usize> = search.path.iter().rev().copied().collect();
            for k in 0..path.len() {
                g.mark_node(path[k], "path");
                if k > 0 {
                    g.mark_edge(path[k - 1], path[k], "path");
                }
            }
            return (path, search.total);
        }
        if !search.cut_off {
            t.note("Nothing was cut off by the limit, so every reachable node has been seen: there is no route");
            return (Vec::new(), search.total);
        }
        search.clear();
        limit += 1;
    }
}

pub fn run(input: &Json, t: &Tracer) {
    let g = t.graph("g", &input["graph"]);
    iterative_deepening(&g, t, input["source"].as_usize(), input["target"].as_usize());
}
