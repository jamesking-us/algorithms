//! Shortest Path Faster Algorithm: Bellman-Ford that relaxes only the edges out of nodes whose cost just went down.

use algoviz::prelude::*;

const INFINITY_COST: f64 = f64::INFINITY;

/// Walk back from v along the edges that set each cost; after n steps the walk is inside the cycle.
fn mark_negative_cycle(g: &TracedGraph, v: usize, parent: &[Option<usize>]) {
    let mut start = v;
    for _ in 0..g.size() {
        start = parent[start].unwrap();
    }
    let mut node = start;
    loop {
        g.mark_node(node, "path");
        g.mark_edge(parent[node].unwrap(), node, "path");
        node = parent[node].unwrap();
        if node == start {
            break;
        }
    }
}

/// Return the cost of the cheapest route from source to each node (infinity if none),
/// or nothing if a negative cycle can be reached from source.
fn spfa(g: &TracedGraph, t: &Tracer, source: usize) -> Option<Vec<f64>> {
    let n = g.size();
    let mut dist = vec![INFINITY_COST; n];
    let mut parent: Vec<Option<usize>> = vec![None; n];
    let mut edges_on_route = vec![0usize; n]; // how many edges the route that set each cost has
    let mut labels = Vec::new();
    for u in 0..n {
        labels.push(g.label(u).to_string());
    }
    let mut hops = t.table("hops", &["edges"], &labels);
    let mut queue = t.queue_of("queue", "g");
    let mut waiting = vec![false; n]; // whether the node is in the queue

    dist[source] = 0.0;
    g.set_value(source, 0);
    hops.set(0, source, 0);
    g.mark_node(source, "frontier");
    queue.push(source);
    waiting[source] = true;
    let mut relaxations = 0;

    while !queue.is_empty() {
        let u = queue.pop();
        waiting[u] = false;
        g.mark_node(u, "active");
        for v in g.neighbors(u) {
            let weight = g.weight(u, v);
            if dist[u] + weight < dist[v] {
                if parent[v] != Some(u) {
                    if let Some(p) = parent[v] {
                        g.mark_edge(p, v, "idle");
                    }
                    g.mark_edge(u, v, "tree");
                    parent[v] = Some(u);
                }
                dist[v] = dist[u] + weight;
                g.set_value(v, dist[v]);
                edges_on_route[v] = edges_on_route[u] + 1;
                hops.set(0, v, edges_on_route[v]);
                relaxations += 1;
                t.set("relaxations", relaxations);
                if edges_on_route[v] >= n {
                    // A route with n edges visits some node twice, and going round that cycle made it cheaper.
                    mark_negative_cycle(g, v, &parent);
                    t.note(
                        "Negative cycle: a route of as many edges as there are nodes got cheaper by going round a loop",
                    );
                    return None;
                }
                if !waiting[v] {
                    queue.push(v);
                    waiting[v] = true;
                    g.mark_node(v, "frontier");
                }
            }
        }
        g.mark_node(u, "visited");
    }

    for v in 0..n {
        if dist[v] < INFINITY_COST {
            g.mark_node(v, "done");
        }
    }
    Some(dist)
}

pub fn run(input: &Json, t: &Tracer) {
    let g = t.graph("g", &input["graph"]);
    spfa(&g, t, input["source"].as_usize());
}
