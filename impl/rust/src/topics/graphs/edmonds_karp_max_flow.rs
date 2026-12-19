//! Edmonds-Karp maximum flow: keep pushing flow along the shortest path that still has room.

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
    table: TracedGrid,
    tail: Vec<usize>,
    head: Vec<usize>,
    capacity: Vec<i64>,
    flow: Vec<i64>,
    touching: Vec<Vec<usize>>, // the edges into and out of each node
}

impl<'a> FlowNetwork<'a> {
    fn new(g: &'a TracedGraph, t: &Tracer) -> FlowNetwork<'a> {
        let mut net = FlowNetwork {
            g,
            table: t.table("edges", &["flow", "limit"], &edge_names(g)),
            tail: Vec::new(),
            head: Vec::new(),
            capacity: Vec::new(),
            flow: Vec::new(),
            touching: vec![Vec::new(); g.size()],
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
            g.label_edge(net.tail[k], net.head[k], &format!("0/{}", net.capacity[k]));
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

    /// Breadth-first search using only edges with room.
    /// Returns, for every node reached, the edge it was reached by (None for the source and for
    /// nodes not reached). The search stops as soon as it reaches the sink.
    fn search(&self, source: usize, sink: usize) -> Vec<Option<usize>> {
        let mut via: Vec<Option<usize>> = vec![None; self.g.size()];
        let mut queue = vec![source];
        let mut next = 0;
        while next < queue.len() {
            let u = queue[next];
            for &k in &self.touching[u] {
                let v = self.other_end(k, u);
                if self.room(k, u) > 0 && v != source && via[v].is_none() {
                    self.g.inspect(self.tail[k], self.head[k]);
                    via[v] = Some(k);
                    queue.push(v);
                    if v == sink {
                        return via;
                    }
                }
            }
            next += 1;
        }
        via
    }

    /// Send `amount` more out of u along edge k. Against the edge's direction, that removes flow.
    fn push(&mut self, k: usize, u: usize, amount: i64) {
        self.flow[k] += if self.tail[k] == u { amount } else { -amount };
        self.table.set(FLOW, k, self.flow[k]);
        self.g.label_edge(self.tail[k], self.head[k], &format!("{}/{}", self.flow[k], self.capacity[k]));
        if self.flow[k] == self.capacity[k] {
            self.g.mark_edge(self.tail[k], self.head[k], "rejected"); // full: no room left forwards
        } else if self.flow[k] > 0 {
            self.g.mark_edge(self.tail[k], self.head[k], "visited");
        } else {
            self.g.mark_edge(self.tail[k], self.head[k], "idle");
        }
    }
}

#[allow(dead_code)]
struct Result {
    total: i64,             // the value of a maximum flow
    flow: Vec<i64>,         // the flow on each edge
    source_side: Vec<bool>, // which nodes are on the source's side of a minimum cut
}

fn max_flow(g: &TracedGraph, t: &Tracer, source: usize, sink: usize) -> Result {
    let mut net = FlowNetwork::new(g, t);
    g.mark_node(sink, "target");
    let mut total = 0;
    t.set("total flow", 0);

    let mut via = net.search(source, sink);
    while via[sink].is_some() {
        // Walk back from the sink to recover the path: each step is (edge, the node the flow leaves).
        let mut steps: Vec<(usize, usize)> = Vec::new();
        let mut v = sink;
        while v != source {
            let k = via[v].unwrap();
            let u = net.other_end(k, v);
            steps.push((k, u));
            v = u;
        }
        steps.reverse();

        let mut bottleneck = net.room(steps[0].0, steps[0].1);
        for &(k, u) in &steps {
            bottleneck = bottleneck.min(net.room(k, u));
        }
        for &(k, _) in &steps {
            g.mark_edge(net.tail[k], net.head[k], "path");
        }
        t.set("bottleneck", bottleneck);
        for &(k, u) in &steps {
            if net.tail[k] != u {
                t.note(format!(
                    "The path runs backwards along {} → {}: {} of that edge's flow is sent another way",
                    g.label(net.tail[k]),
                    g.label(net.head[k]),
                    bottleneck
                ));
            }
            net.push(k, u, bottleneck);
        }
        total += bottleneck;
        t.set("total flow", total);
        via = net.search(source, sink);
    }

    t.note("The search no longer reaches the sink. What it did reach is the source's side of a minimum cut");
    let mut source_side = vec![false; g.size()];
    for u in 0..g.size() {
        source_side[u] = u == source || via[u].is_some();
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
    Result { total, flow: net.flow, source_side }
}

pub fn run(input: &Json, t: &Tracer) {
    let g = t.graph("g", &input["graph"]);
    max_flow(&g, t, input["source"].as_usize(), input["sink"].as_usize());
}
