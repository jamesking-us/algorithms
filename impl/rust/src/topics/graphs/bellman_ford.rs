//! Bellman-Ford: cheapest routes from one source when edge weights may be negative.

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
fn bellman_ford(g: &TracedGraph, t: &Tracer, source: usize) -> Option<Vec<f64>> {
    let n = g.size();
    let mut dist = vec![INFINITY_COST; n];
    let mut parent: Vec<Option<usize>> = vec![None; n];

    dist[source] = 0.0;
    g.set_value(source, 0);
    g.mark_node(source, "frontier");

    for number in 1..=n {
        t.set("pass", number);
        let mut improved = false;
        for &Edge { u, v, weight } in g.edges() {
            g.inspect(u, v);
            if dist[u] + weight < dist[v] {
                if number == n {
                    // A cheapest route has at most n - 1 edges, so only a negative cycle explains this.
                    parent[v] = Some(u);
                    mark_negative_cycle(g, v, &parent);
                    t.note("Negative cycle: every trip round it lowers the cost, so no cheapest route exists");
                    return None;
                }
                if dist[v] == INFINITY_COST {
                    g.mark_node(v, "frontier");
                }
                if parent[v] != Some(u) {
                    if let Some(p) = parent[v] {
                        g.mark_edge(p, v, "idle");
                    }
                    g.mark_edge(u, v, "tree");
                    parent[v] = Some(u);
                }
                dist[v] = dist[u] + weight;
                g.set_value(v, dist[v]);
                improved = true;
            }
        }
        if !improved {
            break; // a whole pass changed nothing, so no later pass can either
        }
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
    bellman_ford(&g, t, input["source"].as_usize());
}
