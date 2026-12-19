//! Topological sort (Kahn's algorithm): order the nodes so that every edge points forward.

use algoviz::prelude::*;

/// Return every node in an order that respects the edges, or fewer nodes if there is a cycle.
fn topological_sort(g: &TracedGraph, t: &Tracer) -> Vec<usize> {
    let mut indegree = vec![0i64; g.size()];
    for edge in g.edges() {
        indegree[edge.v] += 1;
    }
    let mut ready = t.queue_of("ready", "g");
    let mut order = t.list_of("order", "g");

    for u in 0..g.size() {
        g.set_value(u, indegree[u]);
        if indegree[u] == 0 {
            g.mark_node(u, "frontier");
            ready.push(u);
        }
    }

    while !ready.is_empty() {
        let u = ready.pop();
        g.mark_node(u, "active");
        order.append(u);
        for v in g.neighbors(u) {
            indegree[v] -= 1;
            g.set_value(v, indegree[v]);
            if indegree[v] == 0 {
                g.mark_node(v, "frontier");
                ready.push(v);
            }
        }
        g.mark_node(u, "done");
    }

    if order.size() < g.size() {
        for u in 0..g.size() {
            if indegree[u] > 0 {
                g.mark_node(u, "rejected");
            }
        }
        t.note("The nodes that are left wait on each other in a cycle: no order exists");
    }
    order.items().to_vec()
}

pub fn run(input: &Json, t: &Tracer) {
    let g = t.graph("g", &input["graph"]);
    topological_sort(&g, t);
}
