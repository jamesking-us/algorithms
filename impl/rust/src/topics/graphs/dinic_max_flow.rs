//! Dinic's maximum flow: layer the network by distance from the source, then fill every shortest path at once.

use algoviz::prelude::*;

const FLOW: usize = 0; // the two rows of the table
const CAPACITY: usize = 1;

fn edge_names(g: &TracedGraph) -> Vec<String> {
    let mut names = Vec::new();
    for edge in g.edges() {
        names.push(format!("{}→{}", g.label(edge.u), g.label(edge.v)));
    }
    names
}

/// A directed graph whose edge weights are capacities, and the flow currently on each edge.
struct FlowNetwork<'a> {
    g: &'a TracedGraph,
    t: &'a Tracer,
    table: TracedGrid,
    tail: Vec<usize>,
    head: Vec<usize>,
    capacity: Vec<i64>,
    flow: Vec<i64>,
    touching: Vec<Vec<usize>>, // the edges into and out of each node
    level: Vec<i64>,           // how many edges from the source, or -1 if out of reach
    next_edge: Vec<usize>,     // where each node resumes in its list of edges
    dead_end: Vec<bool>,
    explained: bool, // whether the note about dead ends has been shown
}

impl<'a> FlowNetwork<'a> {
    fn new(g: &'a TracedGraph, t: &'a Tracer) -> FlowNetwork<'a> {
        let mut net = FlowNetwork {
            g,
            t,
            table: t.table("edges", &["flow", "limit"], &edge_names(g)),
            tail: Vec::new(),
            head: Vec::new(),
            capacity: Vec::new(),
            flow: Vec::new(),
            touching: vec![Vec::new(); g.size()],
            level: vec![-1; g.size()],
            next_edge: vec![0; g.size()],
            dead_end: vec![false; g.size()],
            explained: false,
        };
        for edge in g.edges() {
            net.tail.push(edge.u);
            net.head.push(edge.v);
            net.capacity.push(edge.weight as i64);
            net.flow.push(0);
        }
        for k in 0..net.capacity.len() {
            net.table.set(CAPACITY, k, net.capacity[k]);
            net.table.set(FLOW, k, 0);
            net.touching[net.tail[k]].push(k);
            net.touching[net.head[k]].push(k);
        }
        net
    }

    fn other_end(&self, k: usize, u: usize) -> usize {
        if self.tail[k] == u { self.head[k] } else { self.tail[k] }
    }

    /// How much more can leave u along edge k: spare capacity forwards, or flow to cancel backwards.
    fn room(&self, k: usize, u: usize) -> i64 {
        if self.tail[k] == u { self.capacity[k] - self.flow[k] } else { self.flow[k] }
    }

    /// Colour edge k by how full it is.
    fn show(&self, k: usize) {
        if self.flow[k] == self.capacity[k] {
            self.g.mark_edge(self.tail[k], self.head[k], "rejected"); // full: no room left forwards
        } else if self.flow[k] > 0 {
            self.g.mark_edge(self.tail[k], self.head[k], "visited");
        } else {
            self.g.mark_edge(self.tail[k], self.head[k], "idle");
        }
    }

    /// Breadth-first search using only edges with room: give every node it reaches its level.
    /// Returns whether the sink was reached, and stops there: nothing as far away as the sink
    /// can be on a shortest path to it. Each node's pointer goes back to its first edge.
    fn find_levels(&mut self, source: usize, sink: usize) -> bool {
        let g = self.g;
        let n = g.size();
        for u in 0..n {
            if self.dead_end[u] {
                self.dead_end[u] = false;
                g.mark_node(u, "idle");
            }
        }
        let mut shown = vec![false; n];
        for u in 0..n {
            shown[u] = self.level[u] != -1;
        }
        self.level = vec![-1; n];
        self.next_edge = vec![0; n];
        self.level[source] = 0;
        g.set_value(source, 0);
        let mut queue = vec![source];
        let mut next = 0;
        while next < queue.len() && self.level[sink] == -1 {
            let u = queue[next];
            for &k in &self.touching[u] {
                let v = self.other_end(k, u);
                if self.room(k, u) > 0 && self.level[v] == -1 && self.level[sink] == -1 {
                    g.inspect(self.tail[k], self.head[k]);
                    self.level[v] = self.level[u] + 1;
                    g.set_value(v, self.level[v]);
                    queue.push(v);
                }
            }
            next += 1;
        }
        for u in 0..n {
            if shown[u] && self.level[u] == -1 {
                g.clear_value(u); // reached in the last phase, out of reach now
            }
        }
        self.level[sink] != -1
    }

    /// Depth-first search: send up to `limit` from u to the sink along one path that gains a level
    /// at every step. Returns how much was sent. An edge that turns out to be useless is never
    /// looked at again in this phase, because the node's pointer has moved past it.
    fn send(&mut self, u: usize, sink: usize, limit: i64) -> i64 {
        let g = self.g;
        if u == sink {
            self.t.set("bottleneck", limit);
            return limit;
        }
        self.t.enter("send", &[("node", g.label(u).into()), ("limit", limit.into())]);
        while self.next_edge[u] < self.touching[u].len() {
            let k = self.touching[u][self.next_edge[u]];
            let v = self.other_end(k, u);
            if self.room(k, u) > 0 && self.level[v] == self.level[u] + 1 && !self.dead_end[v] {
                g.mark_edge(self.tail[k], self.head[k], "path");
                let sent = self.send(v, sink, limit.min(self.room(k, u)));
                if sent > 0 {
                    self.push(k, u, sent);
                    self.t.exit();
                    return sent; // the pointer stays: this edge may have room for the next path too
                }
                self.show(k);
                if !self.explained {
                    self.explained = true;
                    self.t.note(format!(
                        "Nothing more can leave {} in this phase. {}'s pointer moves on, so the phase never tries {} → {} again",
                        g.label(v),
                        g.label(u),
                        g.label(self.tail[k]),
                        g.label(self.head[k])
                    ));
                }
            }
            self.next_edge[u] += 1;
        }
        if self.level[u] > 0 {
            self.dead_end[u] = true; // nothing more can leave u in this phase
            g.mark_node(u, "rejected");
        }
        self.t.exit();
        0
    }

    /// Send `amount` more out of u along edge k. Against the edge's direction, that removes flow.
    fn push(&mut self, k: usize, u: usize, amount: i64) {
        if self.tail[k] != u {
            self.t.note(format!(
                "The path runs backwards along {} → {}: {} of that edge's flow is sent another way",
                self.g.label(self.tail[k]),
                self.g.label(self.head[k]),
                amount
            ));
        }
        self.flow[k] += if self.tail[k] == u { amount } else { -amount };
        self.table.set(FLOW, k, self.flow[k]);
        self.show(k);
    }
}

#[allow(dead_code)]
struct Result {
    total: i64,             // the value of a maximum flow
    flow: Vec<i64>,         // the flow on each edge
    source_side: Vec<bool>, // which nodes are on the source's side of a minimum cut
    phases: i64,            // how many phases it took
}

fn max_flow(g: &TracedGraph, t: &Tracer, source: usize, sink: usize) -> Result {
    let mut net = FlowNetwork::new(g, t);
    g.mark_node(sink, "target");
    let mut total = 0;
    t.set("total flow", 0);
    let mut everything = 0; // no flow can exceed what leaves the source
    for k in 0..net.capacity.len() {
        if net.tail[k] == source {
            everything += net.capacity[k];
        }
    }

    let mut phases = 0;
    while net.find_levels(source, sink) {
        phases += 1;
        t.set("phase", phases);
        // A blocking flow: keep sending along level-gaining paths until none is left.
        let mut sent = net.send(source, sink, everything);
        while sent > 0 {
            total += sent;
            t.set("total flow", total);
            sent = net.send(source, sink, everything);
        }
    }

    t.note(
        "The sink has no level: no path with room is left. The nodes with a level are the source's side of a minimum cut",
    );
    let mut source_side = vec![false; g.size()];
    for u in 0..g.size() {
        source_side[u] = net.level[u] != -1;
        if source_side[u] {
            g.mark_node(u, "visited");
        }
    }
    let mut cut = 0;
    for k in 0..net.capacity.len() {
        if source_side[net.tail[k]] && !source_side[net.head[k]] {
            g.mark_edge(net.tail[k], net.head[k], "target");
            cut += net.capacity[k];
        }
    }
    t.set("cut capacity", cut);
    Result { total, flow: net.flow, source_side, phases }
}

pub fn run(input: &Json, t: &Tracer) {
    let g = t.graph("g", &input["graph"]);
    max_flow(&g, t, input["source"].as_usize(), input["sink"].as_usize());
}
