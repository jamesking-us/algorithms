//! Prim's algorithm: grow a minimum spanning tree outwards from one node.

use algoviz::prelude::*;

const INFINITY_COST: f64 = f64::INFINITY;

/// Return each node's parent in a minimum spanning tree of start's component.
/// The tree's edges are (parent[v], v). The start node and unreachable nodes have no parent.
fn prim(g: &TracedGraph, t: &Tracer, start: usize) -> Vec<Option<usize>> {
    let mut cost = vec![INFINITY_COST; g.size()]; // the cheapest known edge joining each node to the tree
    let mut parent: Vec<Option<usize>> = vec![None; g.size()];
    let mut in_tree = vec![false; g.size()];
    let mut frontier = t.priority_queue_of("frontier", "g");
    let mut total = 0.0;

    cost[start] = 0.0;
    g.set_value(start, 0);
    g.mark_node(start, "frontier");
    frontier.push(start, 0);

    while !frontier.is_empty() {
        let u = frontier.pop();
        if in_tree[u] {
            continue; // a stale entry: u joined the tree earlier by a cheaper edge
        }
        in_tree[u] = true;
        g.mark_node(u, "active");
        if let Some(p) = parent[u] {
            g.mark_edge(p, u, "tree");
            total += cost[u];
            t.set("total weight", total);
        }
        for v in g.neighbors(u) {
            let weight = g.weight(u, v);
            if !in_tree[v] && weight < cost[v] {
                cost[v] = weight;
                parent[v] = Some(u);
                g.set_value(v, weight);
                g.mark_node(v, "frontier");
                frontier.push(v, weight);
            }
        }
        g.mark_node(u, "done");
    }
    parent
}

pub fn run(input: &Json, t: &Tracer) {
    let g = t.graph("g", &input["graph"]);
    prim(&g, t, input["start"].as_usize());
}
