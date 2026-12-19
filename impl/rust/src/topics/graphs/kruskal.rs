//! Kruskal's algorithm: build a minimum spanning tree from the cheapest edges that close no cycle.

use algoviz::prelude::*;

/// Return the root of x's tree, pointing everything on the way straight at it.
fn find(leader: &mut [usize], x: usize) -> usize {
    if leader[x] != x {
        leader[x] = find(leader, leader[x]);
    }
    leader[x]
}

/// Join the trees rooted at a and b, hanging the smaller under the larger.
fn union(leader: &mut [usize], size: &mut [usize], mut a: usize, mut b: usize) {
    if size[a] < size[b] {
        std::mem::swap(&mut a, &mut b);
    }
    leader[b] = a;
    size[a] += size[b];
}

/// Return the edges of a minimum spanning forest, in the order they were chosen.
fn kruskal(g: &TracedGraph, t: &Tracer) -> Vec<Edge> {
    let edges = g.edges();
    let mut by_weight: Vec<usize> = (0..edges.len()).collect();
    // a stable sort: ties keep input order
    by_weight.sort_by(|&a, &b| edges[a].weight.partial_cmp(&edges[b].weight).unwrap());
    let mut leader: Vec<usize> = (0..g.size()).collect(); // union-find: follow leader[] upwards to reach a tree's root
    let mut size = vec![1; g.size()];
    let mut chosen = Vec::new();
    let mut total = 0.0;

    for k in by_weight {
        let Edge { u, v, weight } = edges[k];
        g.inspect(u, v);
        let root_u = find(&mut leader, u);
        let root_v = find(&mut leader, v);
        if root_u == root_v {
            g.mark_edge(u, v, "rejected"); // u and v are already joined: this edge would close a cycle
            continue;
        }
        union(&mut leader, &mut size, root_u, root_v);
        chosen.push(edges[k]);
        g.mark_edge(u, v, "tree");
        total += weight;
        t.set("total weight", total);
    }
    chosen
}

pub fn run(input: &Json, t: &Tracer) {
    let g = t.graph("g", &input["graph"]);
    kruskal(&g, t);
}
