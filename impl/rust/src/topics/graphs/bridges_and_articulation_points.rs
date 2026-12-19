//! Bridges and articulation points: one depth-first search finds every edge and node the graph cannot lose.

use algoviz::prelude::*;

const DISC: usize = 0; // the two rows of the table
const LOW: usize = 1;

fn labels_of(g: &TracedGraph) -> Vec<String> {
    let mut labels = Vec::new();
    for u in 0..g.size() {
        labels.push(g.label(u).to_string());
    }
    labels
}

/// A depth-first search that numbers nodes as it discovers them and tracks how high each subtree can climb.
struct Search<'a> {
    g: &'a TracedGraph,
    t: &'a Tracer,
    times: TracedGrid,
    disc: Vec<i64>, // when each node was discovered, counting from 1; 0: not yet
    low: Vec<i64>,  // the earliest node its subtree reaches with at most one edge that leaves the tree
    clock: i64,
    bridges: Vec<(usize, usize)>,
    is_cut: Vec<bool>,
}

impl<'a> Search<'a> {
    fn new(g: &'a TracedGraph, t: &'a Tracer) -> Search<'a> {
        Search {
            g,
            t,
            times: t.table("times", &["disc", "low"], &labels_of(g)),
            disc: vec![0; g.size()],
            low: vec![0; g.size()],
            clock: 0,
            bridges: Vec::new(),
            is_cut: vec![false; g.size()],
        }
    }

    fn set_low(&mut self, u: usize, time: i64) {
        self.low[u] = time;
        self.times.set(LOW, u, time);
        self.g.set_value(u, time);
    }

    /// Explore everything reachable from u that is not discovered yet. `parent` is None at a root.
    fn visit(&mut self, u: usize, parent: Option<usize>) {
        let g = self.g;
        self.t.enter("visit", &[("node", g.label(u).into())]);
        self.clock += 1;
        self.disc[u] = self.clock;
        self.times.set(DISC, u, self.clock);
        self.set_low(u, self.clock);
        g.mark_node(u, "active");
        let mut children = 0;
        for v in g.neighbors(u) {
            if Some(v) == parent {
                continue; // the edge we came down
            }
            if self.disc[v] == 0 {
                children += 1;
                if parent.is_none() && children == 2 {
                    self.found_root_cut(u);
                }
                g.mark_edge(u, v, "tree");
                self.visit(v, Some(u));
                if self.low[v] < self.low[u] {
                    self.set_low(u, self.low[v]); // whatever v's subtree reaches, u's subtree reaches too
                }
                if self.low[v] > self.disc[u] {
                    self.found_bridge(u, v);
                }
                if parent.is_some() && self.low[v] >= self.disc[u] && !self.is_cut[u] {
                    self.found_cut(u, v);
                }
            } else if self.disc[v] < self.disc[u] {
                g.mark_edge(u, v, "rejected"); // an edge back up to an ancestor: it closes a cycle
                if self.disc[v] < self.low[u] {
                    self.set_low(u, self.disc[v]);
                }
            }
        }
        if !self.is_cut[u] {
            g.mark_node(u, "visited");
        }
        self.t.exit();
    }

    fn found_bridge(&mut self, u: usize, v: usize) {
        let g = self.g;
        let (lu, lv) = (g.label(u), g.label(v));
        self.t.note(format!(
            "low[{lv}] = {} > disc[{lu}] = {}: nothing under {lv} reaches {lu} or higher, so {lu} – {lv} is a bridge",
            self.low[v], self.disc[u]
        ));
        self.bridges.push((u, v));
        g.mark_edge(u, v, "target");
        self.t.set("bridges", self.bridges.len());
    }

    fn found_cut(&mut self, u: usize, v: usize) {
        let g = self.g;
        let (lu, lv) = (g.label(u), g.label(v));
        self.t.note(format!(
            "low[{lv}] = {} ≥ disc[{lu}] = {}: everything under {lv} hangs on {lu}, so {lu} is a cut vertex",
            self.low[v], self.disc[u]
        ));
        self.mark_cut(u);
    }

    fn found_root_cut(&mut self, u: usize) {
        let lu = self.g.label(u);
        self.t.note(format!(
            "{lu} is where the search began and it has a second subtree: only {lu} joins the two, so it is a cut vertex"
        ));
        self.mark_cut(u);
    }

    fn mark_cut(&mut self, u: usize) {
        self.is_cut[u] = true;
        self.g.mark_node(u, "target");
        self.t.set("cut vertices", self.is_cut.iter().filter(|&&cut| cut).count());
    }
}

#[allow(dead_code)]
struct Result {
    bridges: Vec<(usize, usize)>, // (parent, child), in the order they are proved
    cut_vertices: Vec<usize>,
}

/// Return the bridges and the cut vertices of an undirected graph.
fn bridges_and_articulation_points(g: &TracedGraph, t: &Tracer) -> Result {
    let mut search = Search::new(g, t);
    t.set("bridges", 0);
    t.set("cut vertices", 0);
    for start in 0..g.size() {
        if search.disc[start] == 0 {
            search.visit(start, None);
        }
    }
    let mut result = Result { bridges: search.bridges.clone(), cut_vertices: Vec::new() };
    for u in 0..g.size() {
        if search.is_cut[u] {
            result.cut_vertices.push(u);
        }
    }
    result
}

pub fn run(input: &Json, t: &Tracer) {
    let g = t.graph("g", &input["graph"]);
    bridges_and_articulation_points(&g, t);
}
