//! Deadlock detection: when every resource has a single instance, the processes are deadlocked
//! exactly when the wait-for graph has a cycle. Build that graph from the resource-allocation graph,
//! then search it depth first for a cycle.

use algoviz::prelude::*;

#[derive(Clone, Copy, PartialEq)]
enum State {
    Unseen,
    OnPath,
    Finished,
}

/// In the resource-allocation graph an edge P -> R is a request and R -> Q an assignment.
/// P waits for Q when it requests a resource that Q holds. Return the wait-for edges and, for
/// each, the resource it goes through.
fn wait_for_edges(rag: &TracedGraph, processes: usize) -> (Vec<(usize, usize)>, Vec<usize>) {
    let mut edges = Vec::new();
    let mut via = Vec::new();
    for p in 0..processes {
        for r in rag.neighbors(p) {
            // p requests r
            for q in rag.neighbors(r) {
                // r is held by q
                if !edges.contains(&(p, q)) {
                    edges.push((p, q));
                    via.push(r);
                }
            }
        }
    }
    (edges, via)
}

/// The cycle is the path from v down to u, followed by the edge u -> v.
fn record_cycle(g: &TracedGraph, u: usize, v: usize, parent: &[usize], cycle: &mut TracedList<usize>) {
    let mut nodes = vec![u];
    while *nodes.last().unwrap() != v {
        nodes.push(parent[*nodes.last().unwrap()]);
    }
    nodes.reverse();
    for k in 0..nodes.len() {
        cycle.append(nodes[k]);
        g.mark_node(nodes[k], "path");
        g.mark_edge(nodes[k], nodes[(k + 1) % nodes.len()], "path");
    }
}

/// Follow everything u waits for. Return true as soon as a cycle has been found.
fn visit(
    g: &TracedGraph,
    t: &Tracer,
    u: usize,
    state: &mut [State],
    parent: &mut [usize],
    cycle: &mut TracedList<usize>,
) -> bool {
    t.enter("visit", &[("process", g.label(u).into())]);
    state[u] = State::OnPath;
    g.mark_node(u, "active");
    let mut found = false;
    for v in g.neighbors(u) {
        if state[v] == State::OnPath {
            record_cycle(g, u, v, parent, cycle); // v waits, through the path, for u, and u waits for v
            found = true;
        } else if state[v] == State::Unseen {
            parent[v] = u;
            g.mark_edge(u, v, "tree");
            found = visit(g, t, v, state, parent, cycle);
        } else {
            g.mark_edge(u, v, "rejected"); // v is finished: nothing it waits for leads back here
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

/// Return the processes on one cycle of the wait-for graph, in the order they wait for one
/// another, or an empty list if there is no cycle.
fn find_deadlock(g: &TracedGraph, t: &Tracer) -> Vec<usize> {
    let mut state = vec![State::Unseen; g.size()];
    let mut parent = vec![usize::MAX; g.size()];
    let mut cycle = t.list_of::<usize>("deadlocked", "wait-for");
    for start in 0..g.size() {
        if state[start] == State::Unseen && visit(g, t, start, &mut state, &mut parent, &mut cycle) {
            break;
        }
    }
    cycle.items().to_vec()
}

/// Detect a deadlock among the first `processes` nodes of the resource-allocation graph.
fn detect(graph: &Json, processes: usize, t: &Tracer) -> Vec<usize> {
    let rag = t.graph("resources", graph);
    let (edges, via) = wait_for_edges(&rag, processes);
    let nodes: Vec<Json> = graph["nodes"].as_array()[..processes].to_vec();
    let edge_list: Vec<Json> = edges.iter().map(|&(p, q)| Json::from(vec![p, q])).collect();
    let wait_for = t.graph(
        "wait-for",
        &Json::object(vec![
            ("directed", Json::from(true)),
            ("nodes", Json::Array(nodes)),
            ("edges", Json::Array(edge_list)),
        ]),
    );
    let cycle = find_deadlock(&wait_for, t);
    if cycle.is_empty() {
        t.note("Every process finished without waiting, through others, for itself: no deadlock");
        return cycle;
    }
    let mut names = String::new();
    for (k, &p) in cycle.iter().enumerate() {
        if k > 0 {
            names += ", ";
        }
        names += wait_for.label(p);
    }
    t.note(format!("{names} wait for one another in a circle: they are deadlocked"));
    for k in 0..cycle.len() {
        let p = cycle[k];
        let q = cycle[(k + 1) % cycle.len()];
        let edge = edges.iter().position(|&e| e == (p, q)).unwrap();
        let r = via[edge];
        rag.mark_node(p, "path");
        rag.mark_node(r, "path");
        rag.mark_edge(p, r, "path");
        rag.mark_edge(r, q, "path");
    }
    cycle
}

pub fn run(input: &Json, t: &Tracer) {
    t.legend("path", "Deadlocked");
    detect(&input["graph"], input["processes"].as_usize(), t);
}
