//! Breadth-first search: visit nodes in order of their distance from the source.

use algoviz::prelude::*;

/// Return the number of edges on a shortest path from source to each node (-1 if none).
fn breadth_first_search(g: &TracedGraph, t: &Tracer, source: usize) -> Vec<i64> {
    let mut dist = vec![-1; g.size()];
    let mut queue = t.queue_of("queue", "g");

    dist[source] = 0;
    g.set_value(source, 0);
    g.mark_node(source, "frontier");
    queue.push(source);

    while !queue.is_empty() {
        let u = queue.pop();
        g.mark_node(u, "active");
        for v in g.neighbors(u) {
            if dist[v] == -1 {
                dist[v] = dist[u] + 1;
                g.set_value(v, dist[v]);
                g.mark_edge(u, v, "tree");
                g.mark_node(v, "frontier");
                queue.push(v);
            }
        }
        g.mark_node(u, "visited");
    }
    dist
}

pub fn run(input: &Json, t: &Tracer) {
    let g = t.graph("g", &input["graph"]);
    breadth_first_search(&g, t, input["source"].as_usize());
}
