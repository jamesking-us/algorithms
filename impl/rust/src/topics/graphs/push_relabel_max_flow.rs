//! Push-relabel maximum flow: flood the network from a raised source, then let each node pass its surplus downhill.

use algoviz::prelude::*;

const HEIGHT: usize = 0; // the two rows of the table
const EXCESS: usize = 1;

fn node_names(g: &TracedGraph) -> Vec<String> {
    (0..g.size()).map(|u| g.label(u).to_string()).collect()
}

/// A directed graph whose edge weights are capacities, with a height and an excess at each node.
/// The flow on an edge may leave a node holding more than it passes on: that surplus is its excess.
struct Preflow<'a> {
    g: &'a TracedGraph,
    t: &'a Tracer,
    tail: Vec<usize>,
    head: Vec<usize>,
    capacity: Vec<i64>,
    flow: Vec<i64>,
    touching: Vec<Vec<usize>>, // the edges into and out of each node
    height: Vec<i64>,
    excess: Vec<i64>,
    current: Vec<usize>, // where each node resumes in its list of edges
    table: TracedGrid,
    active: TracedQueue<usize>,
    queued: Vec<bool>,
    explained: bool, // whether the note about returning flow to the source has been shown
}

impl<'a> Preflow<'a> {
    fn new(g: &'a TracedGraph, t: &'a Tracer) -> Preflow<'a> {
        let n = g.size();
        let mut net = Preflow {
            g,
            t,
            tail: Vec::new(),
            head: Vec::new(),
            capacity: Vec::new(),
            flow: Vec::new(),
            touching: vec![Vec::new(); n],
            height: vec![0; n],
            excess: vec![0; n],
            current: vec![0; n],
            table: t.table("nodes", &["height", "excess"], &node_names(g)),
            active: t.queue_of("active", "g"),
            queued: vec![false; n],
            explained: false,
        };
        for edge in g.edges() {
            net.tail.push(edge.u);
            net.head.push(edge.v);
            net.capacity.push(edge.weight as i64);
            net.flow.push(0);
        }
        for k in 0..net.capacity.len() {
            g.label_edge(net.tail[k], net.head[k], &format!("0/{}", net.capacity[k]));
            net.touching[net.tail[k]].push(k);
            net.touching[net.head[k]].push(k);
        }
        for u in 0..n {
            net.table.set(HEIGHT, u, 0);
            net.table.set(EXCESS, u, 0);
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

    /// Move `amount` of u's excess along edge k. Against the edge's direction, that removes flow.
    fn push(&mut self, k: usize, u: usize, amount: i64) {
        let v = self.other_end(k, u);
        self.flow[k] += if self.tail[k] == u { amount } else { -amount };
        self.g.label_edge(self.tail[k], self.head[k], &format!("{}/{}", self.flow[k], self.capacity[k]));
        if self.flow[k] == self.capacity[k] {
            self.g.mark_edge(self.tail[k], self.head[k], "rejected"); // full: no room left forwards
        } else if self.flow[k] > 0 {
            self.g.mark_edge(self.tail[k], self.head[k], "visited");
        } else {
            self.g.mark_edge(self.tail[k], self.head[k], "idle");
        }
        self.excess[u] -= amount;
        self.table.set(EXCESS, u, self.excess[u]);
        self.excess[v] += amount;
        self.table.set(EXCESS, v, self.excess[v]);
    }

    fn set_height(&mut self, u: usize, h: i64) {
        self.height[u] = h;
        self.table.set(HEIGHT, u, h);
        self.g.set_value(u, h);
    }

    /// Raise u to one above its lowest neighbour that it can still send to.
    fn relabel(&mut self, u: usize) {
        let mut lowest = -1;
        for &k in &self.touching[u] {
            let v = self.other_end(k, u);
            if self.room(k, u) > 0 && (lowest == -1 || self.height[v] < lowest) {
                lowest = self.height[v];
            }
        }
        self.set_height(u, lowest + 1);
    }

    fn activate(&mut self, v: usize) {
        if !self.queued[v] {
            self.queued[v] = true;
            self.active.push(v);
            self.g.mark_node(v, "frontier");
        }
    }

    /// Push u's excess downhill, one step at a time, raising u whenever nothing below it has room.
    fn discharge(&mut self, u: usize, source: usize, sink: usize) {
        self.g.mark_node(u, "active");
        while self.excess[u] > 0 {
            if self.current[u] == self.touching[u].len() {
                self.relabel(u);
                self.current[u] = 0;
                continue;
            }
            let k = self.touching[u][self.current[u]];
            let v = self.other_end(k, u);
            if self.room(k, u) > 0 {
                self.g.inspect(self.tail[k], self.head[k]);
                if self.height[u] == self.height[v] + 1 {
                    if v == source && !self.explained {
                        self.explained = true;
                        self.t.note(format!(
                            "{} is higher than the source: its surplus goes back where it came from",
                            self.g.label(u)
                        ));
                    }
                    self.push(k, u, self.excess[u].min(self.room(k, u)));
                    if v != source && v != sink {
                        self.activate(v);
                    }
                    continue;
                }
            }
            self.current[u] += 1;
        }
        self.g.mark_node(u, "idle");
    }
}

/// Return the value of a maximum flow, the flow on each edge, and which nodes are on the source's
/// side of a minimum cut.
fn max_flow(g: &TracedGraph, t: &Tracer, source: usize, sink: usize) -> (i64, Vec<i64>, Vec<bool>) {
    let mut net = Preflow::new(g, t);
    let n = g.size();
    g.mark_node(sink, "target");
    for u in 0..n {
        g.set_value(u, 0);
    }
    net.set_height(source, n as i64);
    for i in 0..net.touching[source].len() {
        let k = net.touching[source][i];
        if net.tail[k] == source {
            net.push(k, source, net.capacity[k]); // fill every edge out of the source
            if net.head[k] != sink {
                net.activate(net.head[k]);
            }
        }
    }

    while !net.active.is_empty() {
        let u = net.active.pop();
        net.queued[u] = false;
        net.discharge(u, source, sink);
    }

    let total = net.excess[sink];
    t.set("total flow", total);
    // Some height between 0 and n is empty, and flow never goes down more than one step:
    // nothing can cross that gap, so the nodes above it are the source's side of a minimum cut.
    let mut gap = 1;
    while net.height.contains(&gap) {
        gap += 1;
    }
    t.note(format!(
        "No node has excess and none is at height {gap}. The nodes above that gap are the source's side of a minimum cut"
    ));
    let mut source_side = vec![false; n];
    for u in 0..n {
        source_side[u] = net.height[u] > gap;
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
    (total, net.flow, source_side)
}

pub fn run(input: &Json, t: &Tracer) {
    let g = t.graph("g", &input["graph"]);
    max_flow(&g, t, input["source"].as_usize(), input["sink"].as_usize());
}
