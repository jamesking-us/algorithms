//! Cycle detection in a directed graph: depth-first search that watches its own path.

use algoviz::prelude::*;

#[derive(Clone, Copy, PartialEq)]
enum State {
    Unseen,
    OnPath,
    Finished,
}

/// The cycle is the path from v down to u, followed by the edge u -> v.
fn record_cycle(g: &TracedGraph, u: usize, v: usize, parent: &[Option<usize>], cycle: &mut TracedList<usize>) {
    let mut nodes = vec![u];
    while *nodes.last().unwrap() != v {
        nodes.push(parent[*nodes.last().unwrap()].unwrap());
    }
    nodes.reverse();
    for k in 0..nodes.len() {
        cycle.append(nodes[k]);
        g.mark_node(nodes[k], "path");
        g.mark_edge(nodes[k], nodes[(k + 1) % nodes.len()], "path");
    }
}

/// Explore everything reachable from u. Return true as soon as a cycle has been found.
fn visit(
    g: &TracedGraph,
    t: &Tracer,
    u: usize,
    state: &mut [State],
    parent: &mut [Option<usize>],
    cycle: &mut TracedList<usize>,
) -> bool {
    t.enter("visit", &[("node", g.label(u).into())]);
    state[u] = State::OnPath;
    g.mark_node(u, "active");
    let mut found = false;
    for v in g.neighbors(u) {
        if state[v] == State::OnPath {
            record_cycle(g, u, v, parent, cycle); // v leads to u, and u -> v closes the loop
            found = true;
        } else if state[v] == State::Unseen {
            parent[v] = Some(u);
            g.mark_edge(u, v, "tree");
            found = visit(g, t, v, state, parent, cycle);
        } else {
            g.mark_edge(u, v, "rejected"); // v is finished: nothing beyond it leads back here
        }
        if found {
            break;
        }
    }
    if !found {
        state[u] = State::Finished;
        g.mark_node(u, "visited");
    }
    t.exit();
    found
}

/// Return the nodes of one cycle, in the order the edges run, or an empty list if there is none.
fn find_cycle(g: &TracedGraph, t: &Tracer) -> Vec<usize> {
    let mut state = vec![State::Unseen; g.size()];
    let mut parent: Vec<Option<usize>> = vec![None; g.size()];
    let mut cycle = t.list_of("cycle", "g");

    for start in 0..g.size() {
        if state[start] == State::Unseen && visit(g, t, start, &mut state, &mut parent, &mut cycle) {
            break;
        }
    }
    if cycle.is_empty() {
        t.note("Every node finished without an edge back to the current path: no cycle");
    }
    cycle.items().to_vec()
}

pub fn run(input: &Json, t: &Tracer) {
    let g = t.graph("g", &input["graph"]);
    find_cycle(&g, t);
}
