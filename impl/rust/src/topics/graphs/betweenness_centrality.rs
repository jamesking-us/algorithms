//! Brandes' algorithm: how often each node lies on the shortest paths between two others, from one breadth-first search per node.

use algoviz::prelude::*;

// The rows of the table.
const DISTANCE: usize = 0;
const PATHS: usize = 1;
const DEPENDENCY: usize = 2;

/// Breadth-first search from s, then the dependency of s on every node, farthest nodes first.
fn single_source(
    g: &TracedGraph,
    counts: &mut TracedGrid,
    queue: &mut TracedQueue<usize>,
    order: &mut TracedStack<usize>,
    s: usize,
) -> Vec<f64> {
    let n = g.size();
    let mut distance = vec![-1i64; n];
    let mut paths = vec![0i64; n]; // the number of shortest paths from s
    let mut dependency = vec![0.0; n];
    let mut before: Vec<Vec<usize>> = vec![Vec::new(); n]; // the nodes just before each node on its shortest paths from s
    for v in 0..n {
        counts.clear(DISTANCE, v);
        counts.set(PATHS, v, 0);
        counts.set_real(DEPENDENCY, v, 0.0);
    }

    g.mark_node(s, "pivot");
    distance[s] = 0;
    paths[s] = 1;
    counts.set(DISTANCE, s, 0);
    counts.set(PATHS, s, 1);
    queue.push(s);
    while !queue.is_empty() {
        let v = queue.pop();
        order.push(v);
        if v != s {
            g.mark_node(v, "visited");
        }
        for w in g.neighbors(v) {
            if distance[w] < 0 {
                distance[w] = distance[v] + 1;
                counts.set(DISTANCE, w, distance[w]);
                g.mark_node(w, "frontier");
                queue.push(w);
            }
            if distance[w] == distance[v] + 1 {
                paths[w] += paths[v]; // every shortest path to v, extended by the edge to w
                counts.set(PATHS, w, paths[w]);
                before[w].push(v);
                g.mark_edge(v, w, "tree");
            }
        }
    }

    // Farthest first: when w leaves the stack, everything after it on a shortest path has been counted.
    while !order.is_empty() {
        let w = order.pop();
        counts.set_real(DEPENDENCY, w, dependency[w]);
        for &v in &before[w] {
            dependency[v] += paths[v] as f64 / paths[w] as f64 * (1.0 + dependency[w]);
        }
        if w != s {
            g.mark_node(w, "done");
        }
    }

    for v in 0..n {
        g.mark_node(v, "idle");
        for &w in &before[v] {
            g.mark_edge(w, v, "idle");
        }
    }
    dependency
}

/// Return the betweenness centrality of every node of an unweighted, undirected graph.
///
/// The search from each source is shown step by step for the first `shown` sources; for the others only the totals are.
fn betweenness(g: &TracedGraph, counts: &mut TracedGrid, t: &Tracer, shown: usize) -> Vec<f64> {
    let n = g.size();
    let mut centrality = vec![0.0; n];
    for v in 0..n {
        g.set_value(v, 0);
    }
    let mut queue = t.queue_of("queue", "g");
    let mut order = t.stack_of("order", "g");
    for s in 0..n {
        if s == shown {
            t.note("The other sources work the same way. From here on only the totals are shown");
            for v in 0..n {
                for row in [DISTANCE, PATHS, DEPENDENCY] {
                    counts.clear(row, v);
                }
            }
        }
        t.set("source", g.label(s));
        if s >= shown {
            t.pause();
        }
        let dependency = single_source(g, counts, &mut queue, &mut order, s);
        if s >= shown {
            t.resume();
        }
        for v in 0..n {
            if v != s && dependency[v] > 0.0 {
                centrality[v] += dependency[v];
                g.set_value(v, centrality[v]);
            }
        }
    }
    // Each pair u, v was counted twice: once from u and once from v.
    for v in 0..n {
        centrality[v] /= 2.0;
        g.set_value(v, centrality[v]);
    }
    t.note("Every pair was counted from both ends, so each total is halved");
    let mut highest: f64 = 0.0;
    for v in 0..n {
        highest = highest.max(centrality[v]);
    }
    for v in 0..n {
        if highest > 0.0 && centrality[v] == highest {
            g.mark_node(v, "target");
        }
    }
    centrality
}

pub fn run(input: &Json, t: &Tracer) {
    t.legend("pivot", "Source");
    t.legend("target", "Most central");
    let g = t.graph("g", &input["graph"]);
    let labels: Vec<String> = (0..g.size()).map(|v| g.label(v).to_string()).collect();
    let mut counts = t.table("counts", &["distance", "paths", "dependency"], &labels);
    betweenness(&g, &mut counts, t, input["shown"].as_usize());
}
