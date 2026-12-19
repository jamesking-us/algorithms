//! Bipartite check: try to split the nodes into two sides so that every edge crosses between them.

use algoviz::prelude::*;

/// If the graph is bipartite, side[u] is 0 or 1 and cycle is empty. Otherwise cycle lists the
/// nodes of a cycle of odd length, which proves that no split exists.
#[allow(dead_code)]
struct Result {
    side: Vec<i64>,
    cycle: Vec<usize>,
}

/// Two nodes on the same side are at the same depth: climb from both until the climbs meet.
fn odd_cycle(g: &TracedGraph, parent: &[usize], mut u: usize, mut v: usize) -> Vec<usize> {
    let mut up_from_u = vec![u];
    let mut up_from_v = vec![v];
    g.mark_edge(u, v, "path");
    while u != v {
        g.mark_edge(u, parent[u], "path");
        g.mark_edge(v, parent[v], "path");
        u = parent[u];
        v = parent[v];
        up_from_u.push(u);
        up_from_v.push(v);
    }
    up_from_v.pop(); // the meeting point is already at the end of the other climb
    up_from_u.extend(up_from_v.iter().rev());
    up_from_u
}

/// Two-colour an undirected graph breadth-first, one connected component at a time.
fn bipartite_check(g: &TracedGraph, t: &Tracer) -> Result {
    let mut side = vec![-1i64; g.size()];
    let mut parent = vec![usize::MAX; g.size()];
    let mut queue = t.queue_of("queue", "g");

    for start in 0..g.size() {
        if side[start] != -1 {
            continue; // already coloured as part of an earlier component
        }
        side[start] = 0;
        g.set_value(start, 0);
        g.mark_node(start, "frontier");
        queue.push(start);
        while !queue.is_empty() {
            let u = queue.pop();
            g.mark_node(u, "active");
            for v in g.neighbors(u) {
                if side[v] == -1 {
                    side[v] = 1 - side[u]; // a neighbour must go on the other side
                    parent[v] = u;
                    g.set_value(v, side[v]);
                    g.mark_edge(u, v, "tree");
                    g.mark_node(v, "frontier");
                    queue.push(v);
                } else if side[v] == side[u] {
                    let cycle = odd_cycle(g, &parent, u, v);
                    t.note(format!("{} and {} are joined but on the same side: not bipartite", g.label(u), g.label(v)));
                    return Result { side, cycle };
                }
            }
            g.mark_node(u, "visited");
        }
    }

    t.note("Every edge joins side 0 to side 1: the graph is bipartite");
    Result { side, cycle: Vec::new() }
}

pub fn run(input: &Json, t: &Tracer) {
    let g = t.graph("g", &input["graph"]);
    bipartite_check(&g, t);
}
