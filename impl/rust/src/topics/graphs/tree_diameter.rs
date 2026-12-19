//! Tree diameter: the longest path in a tree, found with two searches. The node farthest from anywhere is one end of it.

use algoviz::prelude::*;

struct Search {
    far: usize,                 // the farthest node
    distance: Vec<i64>,         // every node's distance from the start
    parent: Vec<Option<usize>>, // every node's parent on its path from the start
}

/// Breadth-first search of the tree from start, adding up edge weights along the way.
///
/// Returns the farthest node (the first in node order if several tie), every node's distance and
/// every node's parent on its path from start. In a tree each node has exactly one such path, so
/// the first distance found for a node is its only one.
fn farthest(g: &TracedGraph, queue: &mut TracedQueue<usize>, start: usize) -> Search {
    let n = g.size();
    let mut distance = vec![-1; n];
    let mut parent = vec![None; n];
    distance[start] = 0;
    g.set_value(start, 0);
    g.mark_node(start, "pivot");
    queue.push(start);
    while !queue.is_empty() {
        let u = queue.pop();
        if u != start {
            g.mark_node(u, "visited");
        }
        for v in g.neighbors(u) {
            if distance[v] == -1 {
                distance[v] = distance[u] + g.weight(u, v) as i64;
                parent[v] = Some(u);
                g.set_value(v, distance[v]);
                g.mark_edge(u, v, "tree");
                g.mark_node(v, "frontier");
                queue.push(v);
            }
        }
    }
    let mut far = start;
    for v in 0..n {
        if distance[v] > distance[far] {
            far = v;
        }
    }
    g.mark_node(far, "target");
    Search { far, distance, parent }
}

/// Return the length of the longest path in the tree and the path itself, as a list of nodes.
fn tree_diameter(g: &TracedGraph, t: &Tracer, start: usize) -> (i64, Vec<usize>) {
    let mut queue = t.queue_of("queue", "g");
    let first = farthest(g, &mut queue, start);
    let end = first.far;
    t.note(format!(
        "{} is farthest from {}, so it is one end of a longest path. Search again from {}",
        g.label(end),
        g.label(start),
        g.label(end)
    ));
    for v in 0..g.size() {
        g.clear_value(v);
        if v != end {
            g.mark_node(v, "idle");
        }
        if let Some(p) = first.parent[v] {
            g.mark_edge(p, v, "idle");
        }
    }

    let second = farthest(g, &mut queue, end);
    let other = second.far;
    let mut path = vec![other];
    g.mark_node(other, "path");
    while *path.last().unwrap() != end {
        let v = *path.last().unwrap();
        let p = second.parent[v].unwrap();
        g.mark_edge(p, v, "path");
        g.mark_node(p, "path");
        path.push(p);
    }
    t.set("diameter", second.distance[other]);
    (second.distance[other], path)
}

pub fn run(input: &Json, t: &Tracer) {
    t.legend("pivot", "Start");
    t.legend("target", "Farthest");
    let g = t.graph("g", &input["graph"]);
    tree_diameter(&g, t, input["start"].as_usize());
}
