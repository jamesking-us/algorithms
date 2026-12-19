//! k-core decomposition: peel away every node with fewer than k neighbours left, for k = 1, 2, 3, ...; what survives is the k-core.

use algoviz::prelude::*;

/// Return the core number of every node: the largest k for which it belongs to the k-core.
///
/// The k-core is what is left of an undirected graph after nodes with fewer than k neighbours
/// are removed, again and again, until none is left.
fn core_numbers(g: &TracedGraph, cores: &mut TracedGrid, t: &Tracer) -> Vec<i64> {
    let n = g.size();
    let mut degree = vec![0i64; n];
    for e in g.edges() {
        degree[e.u] += 1;
        degree[e.v] += 1;
    }
    for u in 0..n {
        g.set_value(u, degree[u]);
    }
    let mut removed = vec![false; n];
    let mut core = vec![0; n];
    let mut peel = t.queue_of("peel", "g");
    let mut remaining = n;
    let mut k = 0;
    while remaining > 0 {
        k += 1;
        t.set("k", k);
        let mut queued = vec![false; n];
        for u in 0..n {
            if !removed[u] && degree[u] < k {
                queued[u] = true;
                g.mark_node(u, "frontier");
                peel.push(u);
            }
        }
        while !peel.is_empty() {
            let u = peel.pop();
            removed[u] = true;
            remaining -= 1;
            core[u] = k - 1; // u survived into the (k-1)-core but not into the k-core
            cores.set(0, u, core[u]);
            g.clear_value(u);
            g.mark_node(u, "visited");
            for v in g.neighbors(u) {
                if !removed[v] {
                    g.mark_edge(u, v, "rejected");
                    degree[v] -= 1;
                    g.set_value(v, degree[v]);
                    if degree[v] < k && !queued[v] {
                        queued[v] = true;
                        g.mark_node(v, "frontier");
                        peel.push(v);
                    }
                }
            }
        }
    }

    let mut innermost = 0;
    for u in 0..n {
        innermost = innermost.max(core[u]);
    }
    t.note(format!(
        "The innermost core is the {innermost}-core: every node in it has at least {innermost} neighbours in it"
    ));
    for u in 0..n {
        if core[u] == innermost {
            g.mark_node(u, "target");
        }
    }
    for e in g.edges() {
        if core[e.u] == innermost && core[e.v] == innermost {
            g.mark_edge(e.u, e.v, "target");
        }
    }
    core
}

pub fn run(input: &Json, t: &Tracer) {
    t.legend("frontier", "To peel");
    t.legend("visited", "Peeled");
    t.legend("rejected", "Removed");
    t.legend("target", "Innermost core");
    let g = t.graph("g", &input["graph"]);
    let labels: Vec<String> = (0..g.size()).map(|u| g.label(u).to_string()).collect();
    let mut cores = t.table("cores", &["core"], &labels);
    core_numbers(&g, &mut cores, t);
}
