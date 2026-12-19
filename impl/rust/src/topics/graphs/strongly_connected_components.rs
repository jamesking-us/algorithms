//! Strongly connected components (Kosaraju's algorithm): two depth-first passes.

use algoviz::prelude::*;

/// First pass: ordinary depth-first search that stacks each node at the moment it finishes.
fn explore(g: &TracedGraph, t: &Tracer, u: usize, visited: &mut [bool], finished: &mut TracedStack<usize>) {
    t.enter("explore", &[("node", g.label(u).into())]);
    visited[u] = true;
    g.mark_node(u, "active");
    for v in g.neighbors(u) {
        if !visited[v] {
            explore(g, t, v, visited, finished);
        }
    }
    g.mark_node(u, "visited");
    finished.push(u);
    t.exit();
}

/// Second pass: walk edges backwards from u, gathering every unassigned node that can reach it.
fn collect(g: &TracedGraph, t: &Tracer, u: usize, number: i64, incoming: &[Vec<usize>], component: &mut [i64]) {
    t.enter("collect", &[("node", g.label(u).into())]);
    component[u] = number;
    g.set_value(u, number);
    g.mark_node(u, "done");
    for &p in &incoming[u] {
        g.inspect(p, u);
        if component[p] == 0 {
            g.mark_edge(p, u, "tree");
            collect(g, t, p, number, incoming, component);
        } else if component[p] != number {
            g.mark_edge(p, u, "rejected"); // p is in an earlier component: this edge runs between two
        }
    }
    t.exit();
}

/// Return the component number of each node. Components are numbered from 1 as they are found.
fn strongly_connected_components(g: &TracedGraph, t: &Tracer) -> Vec<i64> {
    let mut incoming: Vec<Vec<usize>> = vec![Vec::new(); g.size()]; // the graph with every edge reversed
    for edge in g.edges() {
        incoming[edge.v].push(edge.u);
    }
    let mut finished = t.stack_of("finished", "g");

    t.set("pass", 1);
    let mut visited = vec![false; g.size()];
    for start in 0..g.size() {
        if !visited[start] {
            explore(g, t, start, &mut visited, &mut finished);
        }
    }

    t.set("pass", 2);
    let mut component = vec![0i64; g.size()]; // 0 means not assigned yet
    let mut count = 0;
    while !finished.is_empty() {
        let root = finished.pop();
        if component[root] == 0 {
            count += 1;
            t.set("components", count);
            collect(g, t, root, count, &incoming, &mut component);
        }
    }
    component
}

pub fn run(input: &Json, t: &Tracer) {
    let g = t.graph("g", &input["graph"]);
    strongly_connected_components(&g, t);
}
