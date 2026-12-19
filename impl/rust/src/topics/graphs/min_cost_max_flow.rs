//! Minimum-cost maximum flow: keep sending flow along the cheapest path that still has room.

use algoviz::prelude::*;

/// A directed graph whose edge weights are costs per unit of flow, with a capacity and a flow on each edge.
struct CostNetwork<'a> {
    g: &'a TracedGraph,
    tail: Vec<usize>,
    head: Vec<usize>,
    cost: Vec<i64>,
    capacity: Vec<i64>,
    flow: Vec<i64>,
}

/// What Bellman-Ford leaves: each node's cost from the source (meaningful where `reached` is set),
/// the edge it was reached by, and the node at the far end of that edge (None where there is none).
struct Paths {
    reached: Vec<bool>,
    dist: Vec<i64>,
    via: Vec<usize>,
    came_from: Vec<Option<usize>>,
}

impl<'a> CostNetwork<'a> {
    fn new(g: &'a TracedGraph, capacity: Vec<i64>) -> CostNetwork<'a> {
        let mut net =
            CostNetwork { g, tail: Vec::new(), head: Vec::new(), cost: Vec::new(), capacity, flow: Vec::new() };
        for edge in g.edges() {
            net.tail.push(edge.u);
            net.head.push(edge.v);
            net.cost.push(edge.weight as i64);
            net.flow.push(0);
        }
        for k in 0..net.capacity.len() {
            g.label_edge(net.tail[k], net.head[k], &format!("0/{} ${}", net.capacity[k], net.cost[k]));
        }
        net
    }

    /// Write flow/capacity and the cost on edge k, and colour it by how full it is.
    fn show(&self, k: usize) {
        self.g.label_edge(
            self.tail[k],
            self.head[k],
            &format!("{}/{} ${}", self.flow[k], self.capacity[k], self.cost[k]),
        );
        if self.flow[k] == self.capacity[k] {
            self.g.mark_edge(self.tail[k], self.head[k], "rejected"); // full: no room left forwards
        } else if self.flow[k] > 0 {
            self.g.mark_edge(self.tail[k], self.head[k], "visited");
        } else {
            self.g.mark_edge(self.tail[k], self.head[k], "idle");
        }
    }

    /// Bellman-Ford from the source over every direction that has room.
    /// Going forwards along an edge costs its cost; going backwards cancels flow and earns the
    /// cost back. Fills in each node's cost from the source, the edge it was reached by, and the
    /// node at the far end of that edge.
    fn cheapest_paths(&self, source: usize, paths: &mut Paths) {
        let n = self.g.size();
        for u in 0..n {
            if paths.reached[u] {
                paths.reached[u] = false;
                self.g.clear_value(u);
            }
        }
        paths.dist = vec![0; n];
        paths.via = vec![0; n];
        paths.came_from = vec![None; n];
        paths.reached[source] = true;
        self.g.set_value(source, 0);
        for _round in 0..n.saturating_sub(1) {
            let mut changed = false;
            for k in 0..self.capacity.len() {
                for forwards in [true, false] {
                    let u = if forwards { self.tail[k] } else { self.head[k] };
                    let v = if forwards { self.head[k] } else { self.tail[k] };
                    let price = if forwards { self.cost[k] } else { -self.cost[k] };
                    let room = if forwards { self.capacity[k] - self.flow[k] } else { self.flow[k] };
                    if room > 0 && paths.reached[u] && (!paths.reached[v] || paths.dist[u] + price < paths.dist[v]) {
                        self.g.inspect(self.tail[k], self.head[k]);
                        paths.reached[v] = true;
                        paths.dist[v] = paths.dist[u] + price;
                        paths.via[v] = k;
                        paths.came_from[v] = Some(u);
                        self.g.set_value(v, paths.dist[v]);
                        changed = true;
                    }
                }
            }
            if !changed {
                break;
            }
        }
    }
}

/// Return the value of a maximum flow, the least total cost of any maximum flow, and the flow on each edge.
fn min_cost_max_flow(
    g: &TracedGraph,
    t: &Tracer,
    capacity: Vec<i64>,
    source: usize,
    sink: usize,
) -> (i64, i64, Vec<i64>) {
    let mut net = CostNetwork::new(g, capacity);
    g.mark_node(sink, "target");
    let mut total = 0;
    let mut spent = 0;
    t.set("total flow", 0);
    t.set("total cost", 0);
    let mut paths = Paths { reached: vec![false; g.size()], dist: Vec::new(), via: Vec::new(), came_from: Vec::new() };

    net.cheapest_paths(source, &mut paths);
    while paths.reached[sink] {
        // Walk back from the sink: each step is (edge, the node the flow leaves).
        let mut steps = Vec::new();
        let mut v = sink;
        while v != source {
            let u = paths.came_from[v].unwrap();
            steps.push((paths.via[v], u));
            v = u;
        }
        steps.reverse();

        let mut bottleneck = -1;
        for &(k, u) in &steps {
            let room = if u == net.tail[k] { net.capacity[k] - net.flow[k] } else { net.flow[k] };
            if bottleneck == -1 || room < bottleneck {
                bottleneck = room;
            }
        }
        for &(k, _) in &steps {
            g.mark_edge(net.tail[k], net.head[k], "path");
        }
        t.set("path cost", paths.dist[sink]);
        t.set("bottleneck", bottleneck);
        for &(k, u) in &steps {
            if net.tail[k] != u {
                t.note(format!(
                    "The path runs backwards along {} → {}: {} of that edge's flow is taken off it, and its cost of {} a unit is refunded",
                    g.label(net.tail[k]),
                    g.label(net.head[k]),
                    bottleneck,
                    net.cost[k]
                ));
                net.flow[k] -= bottleneck;
            } else {
                net.flow[k] += bottleneck;
            }
            net.show(k);
        }
        total += bottleneck;
        spent += bottleneck * paths.dist[sink];
        t.set("total flow", total);
        t.set("total cost", spent);
        net.cheapest_paths(source, &mut paths);
    }

    t.note("No path with room is left: the flow is as large as it can be, and no maximum flow costs less");
    (total, spent, net.flow)
}

pub fn run(input: &Json, t: &Tracer) {
    let g = t.graph("g", &input["graph"]);
    min_cost_max_flow(&g, t, input["capacity"].as_i64_vec(), input["source"].as_usize(), input["sink"].as_usize());
}
