//! Floyd-Warshall: shortest distances between every pair of nodes, allowing one more stopover at a time.

use algoviz::prelude::*;

type Known = Vec<Vec<bool>>;

/// Record a route from i to j of this length if it beats the best one known.
fn shorten(dist: &mut TracedGrid, known: &mut Known, i: usize, j: usize, length: i64) {
    if !known[i][j] || length < dist.value(i, j) {
        known[i][j] = true;
        dist.set(i, j, length);
    }
}

/// Return the length of a shortest route from each node to each node (None if there is none).
fn floyd_warshall(g: &TracedGraph, t: &Tracer) -> Vec<Vec<Option<i64>>> {
    let n = g.size();
    let mut labels = Vec::new();
    for u in 0..n {
        labels.push(g.label(u).to_string());
    }
    let mut dist = t.table("dist", &labels, &labels); // row: from, column: to
    let mut known: Known = vec![vec![false; n]; n]; // known[i][j]: some route from i to j has been found

    for u in 0..n {
        for v in 0..n {
            if u == v {
                known[u][u] = true;
                dist.set(u, u, 0);
            } else {
                dist.set_text(u, v, "∞"); // no route known yet
            }
        }
    }
    for edge in g.edges() {
        shorten(&mut dist, &mut known, edge.u, edge.v, edge.weight as i64);
        if !g.directed() {
            shorten(&mut dist, &mut known, edge.v, edge.u, edge.weight as i64);
        }
    }

    for k in 0..n {
        g.mark_node(k, "active"); // from now on routes may also pass through k
        for i in 0..n {
            if i == k || !known[i][k] {
                continue; // no route from i to k, so none from i through k
            }
            let to_k = dist.get(i, k);
            for j in 0..n {
                if j == k || !known[k][j] {
                    continue;
                }
                let from_k = dist.get(k, j);
                shorten(&mut dist, &mut known, i, j, to_k + from_k);
            }
        }
        g.mark_node(k, "visited");
    }

    let mut result = vec![vec![None; n]; n];
    for i in 0..n {
        for j in 0..n {
            if known[i][j] {
                result[i][j] = Some(dist.value(i, j));
            }
        }
    }
    result
}

pub fn run(input: &Json, t: &Tracer) {
    let g = t.graph("g", &input["graph"]);
    floyd_warshall(&g, t);
}
