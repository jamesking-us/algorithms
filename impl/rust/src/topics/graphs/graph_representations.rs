//! Graph representations: one edge list stored as an adjacency matrix and as adjacency lists.

use algoviz::prelude::*;

/// One row and one column per node: matrix[u][v] is 1 when there is an edge from u to v.
fn build_matrix(g: &TracedGraph, t: &Tracer) -> TracedGrid {
    let n = g.size();
    let mut labels = Vec::new();
    for u in 0..n {
        labels.push(g.label(u).to_string());
    }
    let mut matrix = t.table("matrix", &labels, &labels);
    for u in 0..n {
        for v in 0..n {
            matrix.set(u, v, 0); // every pair of nodes gets a cell, edge or no edge
        }
    }
    matrix
}

/// One list per node, empty to begin with: lists[u] will hold the neighbours of u.
fn build_lists(g: &TracedGraph, t: &Tracer) -> TracedBuckets {
    t.buckets("lists", g.size())
}

/// Record the edge from u to v in both structures. An undirected edge is recorded both ways.
fn add_edge(matrix: &mut TracedGrid, lists: &mut TracedBuckets, u: usize, v: usize, directed: bool) {
    matrix.set(u, v, 1);
    lists.put(u, v);
    if !directed {
        matrix.set(v, u, 1);
        lists.put(v, u);
    }
}

/// Is there an edge from u to v? One cell answers it.
fn matrix_has_edge(matrix: &TracedGrid, u: usize, v: usize) -> bool {
    matrix.get(u, v) == 1
}

/// Where v is in the list of u, or None if there is no edge from u to v. Scans the list.
fn list_position(lists: &TracedBuckets, u: usize, v: usize) -> Option<usize> {
    lists.probe(u);
    (0..lists.size(u)).find(|&i| lists.key(u, i) == v as i64)
}

/// The neighbours of u: every column of row u has to be read.
fn matrix_neighbours(matrix: &TracedGrid, u: usize) -> Vec<usize> {
    let mut neighbours = Vec::new();
    for v in 0..matrix.cols() {
        if matrix.get(u, v) == 1 {
            neighbours.push(v);
        }
    }
    neighbours
}

/// The neighbours of u: its list is the answer.
fn list_neighbours(lists: &TracedBuckets, u: usize) -> Vec<usize> {
    lists.probe(u);
    let mut neighbours = Vec::new();
    for i in 0..lists.size(u) {
        neighbours.push(lists.key(u, i) as usize);
    }
    neighbours
}

/// The labels of some nodes as one piece of text, for display.
fn names(g: &TracedGraph, nodes: &[usize]) -> String {
    let mut text = String::new();
    for &v in nodes {
        if !text.is_empty() {
            text += " ";
        }
        text += g.label(v);
    }
    if text.is_empty() { "none".to_string() } else { text }
}

/// Answer "is there an edge from u to v?" with each structure and show what each one read.
fn ask_edge(g: &TracedGraph, matrix: &TracedGrid, lists: &TracedBuckets, t: &Tracer, u: usize, v: usize) -> bool {
    t.set("question", format!("edge {} to {}?", g.label(u), g.label(v)));
    g.mark_node(u, "active");
    g.mark_node(v, "target");
    let found = matrix_has_edge(matrix, u, v);
    t.set("matrix cells read", 1);
    let position = list_position(lists, u, v);
    t.set("list entries read", position.map_or(lists.size(u), |p| p + 1));
    t.set("answer", if found { "yes" } else { "no" });
    g.mark_node(u, "idle");
    g.mark_node(v, "idle");
    found
}

/// Answer "who are the neighbours of u?" with each structure and show what each one read.
fn ask_neighbours(g: &TracedGraph, matrix: &TracedGrid, lists: &TracedBuckets, t: &Tracer, u: usize) -> Vec<usize> {
    t.set("question", format!("neighbours of {}?", g.label(u)));
    g.mark_node(u, "active");
    let from_matrix = matrix_neighbours(matrix, u);
    t.set("matrix cells read", matrix.cols());
    let from_lists = list_neighbours(lists, u);
    t.set("list entries read", from_lists.len());
    for &v in &from_lists {
        g.mark_node(v, "frontier");
    }
    t.set("answer", names(g, &from_lists));
    for &v in &from_lists {
        g.mark_node(v, "idle");
    }
    g.mark_node(u, "idle");
    from_matrix
}

pub fn run(input: &Json, t: &Tracer) {
    let g = t.graph("g", &input["graph"]);
    let mut matrix = build_matrix(&g, t);
    let mut lists = build_lists(&g, t);
    for edge in g.edges() {
        g.mark_edge(edge.u, edge.v, "done");
        add_edge(&mut matrix, &mut lists, edge.u, edge.v, g.directed());
    }
    for query in input["edge_queries"].as_array() {
        ask_edge(&g, &matrix, &lists, t, query[0].as_usize(), query[1].as_usize());
    }
    for u in input["neighbour_queries"].as_i64_vec() {
        ask_neighbours(&g, &matrix, &lists, t, u as usize);
    }
}
