//! Borůvka's algorithm: in every round, each component of the forest takes its cheapest edge to another component.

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

/// Return the edges of a minimum spanning forest, in the order they were added, and the number of rounds.
fn boruvka(g: &TracedGraph, t: &Tracer) -> (Vec<Edge>, i64) {
    let edges = g.edges().to_vec();
    let m = edges.len();
    let mut leader: Vec<usize> = (0..g.size()).collect(); // union-find: follow leader[] upwards to reach a component's root
    let mut size = vec![1usize; g.size()];
    let mut settled = vec![false; m]; // in the forest, or known to have both ends in one component
    let mut chosen = Vec::new();
    let mut total = 0.0;
    let mut components = g.size();
    let mut rounds = 0;
    t.set("components", components);

    while components > 1 {
        rounds += 1;
        t.set("round", rounds);
        let mut cheapest: Vec<Option<usize>> = vec![None; g.size()]; // for each component's root, its cheapest edge out so far
        let mut picks = vec![0i64; m]; // how many components have each edge as their cheapest
        for k in 0..m {
            if settled[k] {
                continue;
            }
            let edge = edges[k];
            g.inspect(edge.u, edge.v);
            let root_u = find(&mut leader, edge.u);
            let root_v = find(&mut leader, edge.v);
            if root_u == root_v {
                settled[k] = true;
                g.mark_edge(edge.u, edge.v, "rejected"); // both ends are in one component now: never useful again
                continue;
            }
            for root in [root_u, root_v] {
                let best = cheapest[root];
                // Edges come in input order, so on equal weights the earlier edge stays: every component breaks ties alike.
                if best.is_none_or(|b| edge.weight < edges[b].weight) {
                    if let Some(b) = best {
                        picks[b] -= 1;
                        if picks[b] == 0 {
                            g.mark_edge(edges[b].u, edges[b].v, "idle");
                        }
                    }
                    cheapest[root] = Some(k);
                    picks[k] += 1;
                    if picks[k] == 1 {
                        g.mark_edge(edge.u, edge.v, "frontier");
                    }
                }
            }
        }

        if cheapest.iter().all(|best| best.is_none()) {
            t.note(format!(
                "No edge leaves any component: the graph is in {components} pieces, and each now has a spanning tree"
            ));
            break;
        }
        for root in 0..g.size() {
            let Some(k) = cheapest[root] else { continue };
            let edge = edges[k];
            let root_u = find(&mut leader, edge.u);
            let root_v = find(&mut leader, edge.v);
            if root_u == root_v {
                continue; // the component at the other end picked this edge too, and it is already in
            }
            union(&mut leader, &mut size, root_u, root_v);
            settled[k] = true;
            chosen.push(edge);
            g.mark_edge(edge.u, edge.v, "tree");
            total += edge.weight;
            t.set("total weight", total);
            components -= 1;
            t.set("components", components);
        }
    }
    (chosen, rounds)
}

pub fn run(input: &Json, t: &Tracer) {
    let g = t.graph("g", &input["graph"]);
    boruvka(&g, t);
}
