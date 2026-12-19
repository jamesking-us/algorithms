//! Karger's randomised minimum cut: contract random edges until two groups of nodes remain, and keep the
//! lightest cut found over many independent runs.

use algoviz::prelude::*;

/// The total weight of the edges with one end on each side.
fn cut_weight(edges: &[Edge], side: &[bool]) -> i64 {
    let mut total = 0;
    for e in edges {
        if side[e.u] != side[e.v] {
            total += e.weight as i64;
        }
    }
    total
}

/// The lightest cut, by trying every way to split the nodes in two (node 0 stays on the first side).
fn true_minimum(g: &TracedGraph) -> i64 {
    let n = g.size();
    let mut best = -1;
    for mask in 1u64..(1 << (n - 1)) {
        let mut side = vec![false; n];
        for u in 1..n {
            side[u] = (mask >> (u - 1)) & 1 == 1;
        }
        let weight = cut_weight(g.edges(), &side);
        if best == -1 || weight < best {
            best = weight;
        }
    }
    best
}

/// One run: while more than two groups remain, pick an edge between two groups at random, with probability
/// in proportion to its weight, and merge its groups. Returns the group of each node at the end.
fn contract(g: &TracedGraph, prng: &mut Prng, t: &Tracer) -> Vec<usize> {
    let edges = g.edges();
    let n = g.size();
    let mut group: Vec<usize> = (0..n).collect(); // every node starts as a group of its own
    let mut inside = vec![false; edges.len()]; // whether the edge now joins two nodes of one group
    let mut groups = n;
    while groups > 2 {
        let mut total = 0;
        for e in edges {
            if group[e.u] != group[e.v] {
                total += e.weight as i64;
            }
        }
        if total == 0 {
            break; // the graph is not connected: the groups left are already cut apart by nothing
        }
        let mut pick = prng.next_int(total); // a point along the crossing edges laid end to end
        let mut chosen = 0;
        for (k, e) in edges.iter().enumerate() {
            if group[e.u] != group[e.v] {
                if pick < e.weight as i64 {
                    chosen = k;
                    break;
                }
                pick -= e.weight as i64;
            }
        }
        let u = edges[chosen].u;
        let v = edges[chosen].v;
        let keep = group[u];
        let gone = group[v];
        g.mark_edge(u, v, "tree");
        inside[chosen] = true;
        for x in 0..n {
            if group[x] == gone {
                group[x] = keep;
            }
        }
        groups -= 1;
        t.set("groups", groups);
        for (k, e) in edges.iter().enumerate() {
            if !inside[k] && group[e.u] == group[e.v] {
                inside[k] = true;
                g.mark_edge(e.u, e.v, "rejected"); // a loop on the merged group: it can never be cut
            }
        }
    }
    group
}

/// Colour the two groups and the edges between them.
fn show_cut(g: &TracedGraph, group: &[usize]) {
    for u in 0..g.size() {
        g.mark_node(u, if group[u] == group[0] { "active" } else { "done" });
    }
    for e in g.edges() {
        if group[e.u] != group[e.v] {
            g.mark_edge(e.u, e.v, "target");
        }
    }
}

fn clear(g: &TracedGraph) {
    for u in 0..g.size() {
        g.mark_node(u, "idle");
    }
    for e in g.edges() {
        g.mark_edge(e.u, e.v, "idle");
    }
}

/// Return the lightest cut found in `runs` runs. The first `shown` runs are traced step by step.
fn karger(g: &TracedGraph, runs: i64, shown: i64, prng: &mut Prng, t: &Tracer) -> i64 {
    let n = g.size();
    let minimum = true_minimum(g);
    let chart = t.plot_with(
        "cuts",
        &["cut found", "best so far"],
        "run",
        "cut weight",
        &PlotOptions { steps: &["best so far"], ..Default::default() },
    );
    chart.reference("minimum cut", minimum);
    let mut best = -1;
    let mut best_group = Vec::new();
    let mut hits = 0;
    for run in 1..=runs {
        let quiet = run > shown;
        if run == shown + 1 {
            t.note(format!("Skipping ahead: the other {} runs are shown only on the chart", runs - shown));
        }
        if quiet {
            t.pause();
        }
        t.set("run", run);
        if run > 1 {
            clear(g);
        }
        let group = contract(g, prng, t);
        let side: Vec<bool> = (0..n).map(|u| group[u] == group[0]).collect();
        let cut = cut_weight(g.edges(), &side);
        show_cut(g, &group);
        t.resume();
        if !quiet {
            t.note(format!("Run {run}: two groups remain, and the edges between them weigh {cut}"));
        }
        if cut == minimum {
            hits += 1;
        }
        if best == -1 || cut < best {
            best = cut;
            best_group = group;
        }
        chart.add("cut found", run, cut);
        chart.add("best so far", run, best);
    }
    if runs > shown {
        clear(g);
        show_cut(g, &best_group);
    }
    t.set("best cut", best);
    t.set("runs that found the minimum", hits);
    let pairs = (n * (n - 1) / 2).to_string();
    t.note(format!(
        "{hits} of {runs} runs found a cut of weight {minimum}, the minimum. For {n} nodes the theory promises at least 1 run in {pairs}: {pairs} runs all miss with probability below 1/e, and {pairs} times ln n runs below 1/n"
    ));
    best
}

pub fn run(input: &Json, t: &Tracer) {
    t.legend("tree", "Contracted");
    t.legend("rejected", "Inside a group");
    t.legend("target", "Cut edge");
    t.legend("active", "Side of the first node");
    t.legend("done", "Other side");
    let g = t.graph("g", &input["graph"]);
    let mut prng = Prng::new(input["seed"].as_u64());
    karger(&g, input["runs"].as_i64(), input["shown"].as_i64(), &mut prng, t);
}
