//! Shortest paths in a DAG: put the nodes in topological order, then relax every edge once, in that order.

use algoviz::prelude::*;

const INFINITY_COST: f64 = f64::INFINITY;

/// Kahn's algorithm: return the nodes in an order where every edge points forward.
fn topological_order(g: &TracedGraph, t: &Tracer) -> Vec<usize> {
    let mut indegree = vec![0; g.size()];
    for e in g.edges() {
        indegree[e.v] += 1;
    }
    let mut ready = t.queue_of("ready", "g");
    let mut order = t.list_of("order", "g");
    for u in 0..g.size() {
        if indegree[u] == 0 {
            ready.push(u);
        }
    }
    while !ready.is_empty() {
        let u = ready.pop();
        order.append(u);
        g.mark_node(u, "visited");
        for v in g.neighbors(u) {
            indegree[v] -= 1;
            if indegree[v] == 0 {
                ready.push(v);
            }
        }
    }
    order.items().to_vec()
}

/// Return the cost of the cheapest route from source to each node (infinity if none).
///
/// With `longest`, return the cost of the dearest route instead (minus infinity if none).
/// Edge weights may be negative; the graph must have no cycle.
fn dag_shortest_paths(g: &TracedGraph, t: &Tracer, source: usize, longest: bool) -> Vec<f64> {
    let order = topological_order(g, t);
    if longest {
        t.note("Every edge points forward in this order. One pass keeps the larger candidate at each node: the longest routes");
    } else {
        t.note("Every edge points forward in this order, so one pass relaxes each edge after its tail is final");
    }
    let unreached = if longest { -INFINITY_COST } else { INFINITY_COST };
    let mut dist = vec![unreached; g.size()];
    let mut parent: Vec<Option<usize>> = vec![None; g.size()];
    dist[source] = 0.0;
    g.set_value(source, 0);

    for &u in &order {
        if dist[u] == unreached {
            g.mark_node(u, "rejected"); // no route from the source reaches u
            continue;
        }
        g.mark_node(u, "active");
        for v in g.neighbors(u) {
            let candidate = dist[u] + g.weight(u, v);
            let better = if longest { candidate > dist[v] } else { candidate < dist[v] };
            if better {
                if let Some(p) = parent[v] {
                    g.mark_edge(p, v, "idle");
                }
                dist[v] = candidate;
                parent[v] = Some(u);
                g.set_value(v, candidate);
                g.mark_edge(u, v, "tree");
            }
        }
        g.mark_node(u, "done");
    }
    dist
}

pub fn run(input: &Json, t: &Tracer) {
    let g = t.graph("g", &input["graph"]);
    dag_shortest_paths(&g, t, input["source"].as_usize(), input["longest"].as_bool());
}
