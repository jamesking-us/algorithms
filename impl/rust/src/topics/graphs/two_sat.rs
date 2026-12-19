//! 2-SAT: decide whether clauses of two literals can all hold at once, from the strongly connected components of the implication graph.

use algoviz::prelude::*;

/// Literal +i (variable i is true) is node 2(i - 1); literal -i (it is false) is the node after it.
fn node(literal: i64) -> usize {
    (2 * (literal.abs() - 1) + if literal < 0 { 1 } else { 0 }) as usize
}

/// The edges of the implication graph: a clause (a or b) means "not a implies b" and "not b implies a".
fn implications(clauses: &Json) -> Json {
    let mut edges = Vec::new();
    for clause in clauses.as_array() {
        let a = clause[0].as_i64();
        let b = clause[1].as_i64();
        edges.push(Json::from(vec![node(-a), node(b)]));
        if a != b {
            edges.push(Json::from(vec![node(-b), node(a)]));
        }
    }
    Json::Array(edges)
}

/// First pass: depth-first search that stacks each node at the moment it finishes.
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
        }
    }
    t.exit();
}

/// Kosaraju's algorithm. Returns each node's component, numbered from 1 in topological order.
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

/// Return a value for each variable that makes every clause true, or nothing if there is none.
/// Node 2i of g is variable i, node 2i + 1 its negation, and every edge is an implication.
fn satisfy(g: &TracedGraph, t: &Tracer) -> Option<Vec<bool>> {
    let component = strongly_connected_components(g, t);
    let mut values = Vec::new();
    for i in 0..g.size() / 2 {
        let x = 2 * i;
        let not_x = 2 * i + 1;
        if component[x] == component[not_x] {
            g.mark_node(x, "rejected");
            g.mark_node(not_x, "rejected");
            t.note(format!(
                "{} and {} are in one component, so each implies the other: no values work",
                g.label(x),
                g.label(not_x)
            ));
            return None;
        }
        // Components are numbered in topological order. Make true the literal whose component comes later:
        // nothing it leads to can lead back to its negation.
        let value = component[x] > component[not_x];
        g.mark_node(if value { x } else { not_x }, "path");
        g.mark_node(if value { not_x } else { x }, "rejected");
        t.set(g.label(x), if value { "true" } else { "false" });
        values.push(value);
    }
    Some(values)
}

/// The clauses written out, such as "(x1 ∨ ¬x2) ∧ (x2 ∨ x3)".
fn formula(literals: &Json, clauses: &Json) -> String {
    let mut text = String::new();
    for clause in clauses.as_array() {
        let a = literals[node(clause[0].as_i64())]["label"].as_str();
        let b = literals[node(clause[1].as_i64())]["label"].as_str();
        let open = if text.is_empty() { "(" } else { " ∧ (" };
        text += &format!("{open}{a} ∨ {b})");
    }
    text
}

pub fn run(input: &Json, t: &Tracer) {
    let literals = &input["literals"];
    let clauses = &input["clauses"];
    t.set("formula", formula(literals, clauses));
    let g = t.graph(
        "g",
        &Json::object(vec![
            ("directed", Json::from(true)),
            ("nodes", literals.clone()),
            ("edges", implications(clauses)),
        ]),
    );
    satisfy(&g, t);
}
