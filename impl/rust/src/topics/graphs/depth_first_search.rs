//! Depth-first search: follow one route as far as it goes, then back up and try the next.

use algoviz::prelude::*;

fn visit(g: &TracedGraph, t: &Tracer, u: usize, visited: &mut [bool], order: &mut TracedList<usize>) {
    t.enter("visit", &[("node", g.label(u).into())]);
    visited[u] = true;
    order.append(u);
    g.set_value(u, order.size());
    g.mark_node(u, "active");
    for v in g.neighbors(u) {
        if !visited[v] {
            g.mark_edge(u, v, "tree");
            visit(g, t, v, visited, order);
        }
    }
    g.mark_node(u, "visited");
    t.exit();
}

/// Return the nodes that can be reached from source, in the order they were discovered.
fn depth_first_search(g: &TracedGraph, t: &Tracer, source: usize) -> Vec<usize> {
    let mut visited = vec![false; g.size()];
    let mut order = t.list_of("order", "g");
    visit(g, t, source, &mut visited, &mut order);
    order.items().to_vec()
}

pub fn run(input: &Json, t: &Tracer) {
    let g = t.graph("g", &input["graph"]);
    depth_first_search(&g, t, input["source"].as_usize());
}
