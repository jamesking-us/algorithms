//! Graph colouring: give each node the smallest colour no neighbour has, and see how much the order matters.

use algoviz::prelude::*;

/// Colour the nodes one at a time in the given order. Colours are numbered from 1.
/// Returns the colour of each node. `name` labels the order on screen.
fn greedy_colouring(g: &TracedGraph, t: &Tracer, order: &[usize], name: &str) -> Vec<usize> {
    let mut colour = vec![0usize; g.size()]; // 0: not coloured yet
    let mut used = 0;
    // taken_by[c] == u means a neighbour of u has colour c. One vector serves every node without being cleared.
    let mut taken_by: Vec<Option<usize>> = vec![None; g.size() + 2];
    let mut coloured = t.list_of(name, "g");
    for &u in order {
        g.mark_node(u, "active");
        for v in g.neighbors(u) {
            taken_by[colour[v]] = Some(u);
        }
        let mut c = 1;
        while taken_by[c] == Some(u) {
            c += 1;
        }
        colour[u] = c;
        g.set_value(u, c);
        g.mark_node(u, "done");
        coloured.append(u);
        if c > used {
            used = c;
            t.set(format!("colours, {name}"), used);
        }
    }
    colour
}

/// The nodes sorted by how many neighbours they have, most first. Ties keep their numbering.
fn largest_degree_first(g: &TracedGraph) -> Vec<usize> {
    let mut degree = vec![0usize; g.size()];
    for edge in g.edges() {
        degree[edge.u] += 1;
        degree[edge.v] += 1;
    }
    let mut order: Vec<usize> = (0..g.size()).collect();
    order.sort_by_key(|&u| std::cmp::Reverse(degree[u])); // stable
    order
}

pub fn run(input: &Json, t: &Tracer) {
    let g = t.graph("g", &input["graph"]);
    let order: Vec<usize> = input["order"].as_i64_vec().iter().map(|&u| u as usize).collect();
    greedy_colouring(&g, t, &order, "given order");

    t.note("The same graph again, this time colouring the nodes with the most neighbours first");
    for u in 0..g.size() {
        g.clear_value(u);
        g.mark_node(u, "idle");
    }
    greedy_colouring(&g, t, &largest_degree_first(&g), "degree order");
}
