//! Dijkstra's algorithm: cheapest routes from one source when no edge weight is negative.

use algoviz::prelude::*;

const INFINITY_COST: f64 = f64::INFINITY;

/// Return the cost of the cheapest route from source to each node (infinity if none).
fn dijkstra(g: &TracedGraph, t: &Tracer, source: usize) -> Vec<f64> {
    let mut dist = vec![INFINITY_COST; g.size()];
    let mut parent: Vec<Option<usize>> = vec![None; g.size()];
    let mut done = vec![false; g.size()];
    let mut frontier = t.priority_queue_of("frontier", "g");

    dist[source] = 0.0;
    g.set_value(source, 0);
    g.mark_node(source, "frontier");
    frontier.push(source, 0);

    while !frontier.is_empty() {
        let u = frontier.pop();
        if done[u] {
            continue; // a stale entry: u was settled earlier by a cheaper route
        }
        done[u] = true;
        g.mark_node(u, "active");
        for v in g.neighbors(u) {
            let candidate = dist[u] + g.weight(u, v);
            if candidate < dist[v] {
                if let Some(p) = parent[v] {
                    g.mark_edge(p, v, "idle");
                }
                dist[v] = candidate;
                parent[v] = Some(u);
                g.set_value(v, candidate);
                g.mark_edge(u, v, "tree");
                g.mark_node(v, "frontier");
                frontier.push(v, candidate);
            }
        }
        g.mark_node(u, "done");
    }
    dist
}

pub fn run(input: &Json, t: &Tracer) {
    let g = t.graph("g", &input["graph"]);
    dijkstra(&g, t, input["source"].as_usize());
}
