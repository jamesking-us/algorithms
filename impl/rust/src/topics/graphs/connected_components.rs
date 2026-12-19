//! Connected components: split an undirected graph into its separate pieces.

use algoviz::prelude::*;

/// Return the component number of each node. Components are numbered from 1 as they are found.
fn connected_components(g: &TracedGraph, t: &Tracer) -> Vec<i64> {
    let mut component = vec![0i64; g.size()]; // 0 means not reached yet
    let mut count = 0;
    let mut queue = t.queue_of("queue", "g");

    for start in 0..g.size() {
        if component[start] != 0 {
            continue; // already part of an earlier component
        }
        count += 1;
        t.set("components", count);
        component[start] = count;
        g.set_value(start, count);
        g.mark_node(start, "frontier");
        queue.push(start);

        while !queue.is_empty() {
            let u = queue.pop();
            g.mark_node(u, "active");
            for v in g.neighbors(u) {
                if component[v] == 0 {
                    component[v] = count;
                    g.set_value(v, count);
                    g.mark_edge(u, v, "tree");
                    g.mark_node(v, "frontier");
                    queue.push(v);
                }
            }
            g.mark_node(u, "visited");
        }
    }
    component
}

pub fn run(input: &Json, t: &Tracer) {
    let g = t.graph("g", &input["graph"]);
    connected_components(&g, t);
}
