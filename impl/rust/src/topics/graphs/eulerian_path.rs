//! Eulerian path: Hierholzer's algorithm walks until it is stuck, then backs up to pick up the edges it missed.

use algoviz::prelude::*;

/// Return the nodes of a walk that uses every edge exactly once, or nothing if there is no such walk.
fn eulerian_trail(g: &TracedGraph, t: &Tracer) -> Vec<usize> {
    let n = g.size();
    let mut ends: Vec<(usize, usize)> = Vec::new();
    let mut touching: Vec<Vec<usize>> = vec![Vec::new(); n]; // the edges at each node
    for edge in g.edges() {
        touching[edge.u].push(ends.len());
        touching[edge.v].push(ends.len());
        ends.push((edge.u, edge.v));
    }

    // A walk enters and leaves a node in pairs of edges, so only its two ends may have an odd number.
    let mut unused = vec![0usize; n]; // edges at each node that the walk has not used yet
    let mut odd = Vec::new();
    for u in 0..n {
        unused[u] = touching[u].len();
        g.set_value(u, unused[u]);
        if unused[u] % 2 == 1 {
            odd.push(u);
        }
    }
    for &u in &odd {
        g.mark_node(u, "target");
    }
    t.set("odd nodes", odd.len());
    if odd.len() > 2 {
        t.note(format!(
            "{} nodes have an odd number of edges. A walk uses up the edges of every node it passes through two at a time, so only its two ends can be odd: no walk uses every edge once",
            odd.len()
        ));
        return Vec::new();
    }
    let mut start = 0;
    if odd.len() == 2 {
        t.note(format!(
            "Two nodes are odd, so the walk must start at one and end at the other. Start at {}",
            g.label(odd[0])
        ));
        start = odd[0];
    } else {
        t.note("No node is odd, so the walk can start anywhere and will end where it started");
        while start + 1 < n && unused[start] == 0 {
            start += 1;
        }
    }

    let mut used = vec![false; ends.len()];
    let mut looked = vec![0usize; n]; // how many of each node's edges the walk has already looked at
    let mut stack = t.stack_of("stack", "g");
    let mut trail = t.list_of("trail", "g");
    stack.push(start);
    g.mark_node(start, "active");
    while !stack.is_empty() {
        let u = stack.top();
        while looked[u] < touching[u].len() && used[touching[u][looked[u]]] {
            looked[u] += 1;
        }
        if looked[u] < touching[u].len() {
            // Walk on along an unused edge.
            let k = touching[u][looked[u]];
            let v = if ends[k].0 == u { ends[k].1 } else { ends[k].0 };
            used[k] = true;
            g.mark_edge(u, v, "tree");
            unused[u] -= 1;
            g.set_value(u, unused[u]);
            unused[v] -= 1;
            g.set_value(v, unused[v]);
            g.mark_node(u, "frontier");
            stack.push(v);
            g.mark_node(v, "active");
        } else {
            // Stuck: every edge here is used, so this node's place in the trail is settled.
            stack.pop();
            g.mark_node(u, "done");
            if !trail.is_empty() {
                g.mark_edge(trail.get(trail.size() - 1), u, "path");
            }
            trail.append(u);
        }
    }

    if trail.size() != ends.len() + 1 {
        t.note(
            "The walk is over but some edges were never reached: the graph is in separate pieces, so no walk uses them all",
        );
        return Vec::new();
    }
    trail.items().to_vec()
}

pub fn run(input: &Json, t: &Tracer) {
    let g = t.graph("g", &input["graph"]);
    eulerian_trail(&g, t);
}
