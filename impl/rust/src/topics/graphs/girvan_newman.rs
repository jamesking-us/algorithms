//! Girvan-Newman: find communities by removing, again and again, the edge that the most shortest paths cross.

use algoviz::prelude::*;

type Ends = Vec<(usize, usize)>;

/// For every edge still present, the number of shortest paths between pairs of nodes that cross it.
///
/// A pair joined by several shortest paths shares its one unit equally among them. This is Brandes'
/// method: one breadth-first search per source, then a pass back from the farthest nodes.
fn edge_betweenness(n: usize, ends: &Ends, present: &[bool]) -> Vec<f64> {
    let mut adjacent: Vec<Vec<(usize, usize)>> = vec![Vec::new(); n]; // (neighbour, edge number)
    for (k, &(u, v)) in ends.iter().enumerate() {
        if present[k] {
            adjacent[u].push((v, k));
            adjacent[v].push((u, k));
        }
    }
    let mut score = vec![0.0; ends.len()];
    for s in 0..n {
        let mut distance = vec![-1i64; n];
        let mut paths = vec![0i64; n];
        let mut before: Vec<Vec<(usize, usize)>> = vec![Vec::new(); n];
        let mut order = Vec::new();
        distance[s] = 0;
        paths[s] = 1;
        let mut queue = vec![s];
        let mut head = 0;
        while head < queue.len() {
            let v = queue[head];
            order.push(v);
            for &(w, k) in &adjacent[v] {
                if distance[w] < 0 {
                    distance[w] = distance[v] + 1;
                    queue.push(w);
                }
                if distance[w] == distance[v] + 1 {
                    paths[w] += paths[v];
                    before[w].push((v, k));
                }
            }
            head += 1;
        }
        let mut dependency = vec![0.0; n];
        for &w in order.iter().rev() {
            for &(v, k) in &before[w] {
                let share = paths[v] as f64 / paths[w] as f64 * (1.0 + dependency[w]);
                score[k] += share;
                dependency[v] += share;
            }
        }
    }
    for value in score.iter_mut() {
        *value /= 2.0; // every pair was counted from both ends
    }
    score
}

/// Number the connected components 0, 1, 2, ... in order of their smallest node.
fn communities(n: usize, ends: &Ends, present: &[bool]) -> Vec<usize> {
    let mut adjacent: Vec<Vec<usize>> = vec![Vec::new(); n];
    for (k, &(u, v)) in ends.iter().enumerate() {
        if present[k] {
            adjacent[u].push(v);
            adjacent[v].push(u);
        }
    }
    let mut group: Vec<Option<usize>> = vec![None; n];
    let mut count = 0;
    for s in 0..n {
        if group[s].is_some() {
            continue;
        }
        group[s] = Some(count);
        let mut queue = vec![s];
        let mut head = 0;
        while head < queue.len() {
            for &w in &adjacent[queue[head]] {
                if group[w].is_none() {
                    group[w] = Some(count);
                    queue.push(w);
                }
            }
            head += 1;
        }
        count += 1;
    }
    group.into_iter().map(|c| c.unwrap()).collect()
}

/// How much more the communities hold of the original edges than random wiring with the same degrees would.
///
/// Q = sum over communities c of L_c / m - (d_c / 2m)^2, where L_c counts the edges inside c and d_c adds up
/// the degrees of its nodes. Worked in whole numbers as (4m sum L_c - sum d_c^2) / 4m^2.
fn modularity(n: usize, ends: &Ends, group: &[usize]) -> f64 {
    let m = ends.len() as i64;
    if m == 0 {
        return 0.0;
    }
    let mut inside = vec![0i64; n];
    let mut degree = vec![0i64; n];
    for &(u, v) in ends {
        degree[group[u]] += 1;
        degree[group[v]] += 1;
        if group[u] == group[v] {
            inside[group[u]] += 1;
        }
    }
    let mut numerator = 0;
    for c in 0..n {
        numerator += 4 * m * inside[c] - degree[c] * degree[c];
    }
    numerator as f64 / (4 * m * m) as f64
}

/// Write each node's community number beside it, where it changed.
fn show(g: &TracedGraph, t: &Tracer, shown: &mut [Option<usize>], group: &[usize]) {
    for x in 0..g.size() {
        if shown[x] != Some(group[x]) {
            shown[x] = Some(group[x]);
            g.set_value(x, group[x]);
        }
    }
    t.set("communities", group.iter().max().unwrap() + 1);
}

/// Remove every edge in turn and return the split into communities with the highest modularity, and that modularity.
fn girvan_newman(g: &mut TracedGraph, chart: &TracedPlot, t: &Tracer) -> (Vec<usize>, f64) {
    let n = g.size();
    let mut ends = Ends::new();
    for e in g.edges() {
        ends.push((e.u, e.v));
    }
    let m = ends.len();
    let mut present = vec![true; m];
    let mut shown = vec![None; n];
    let mut group = communities(n, &ends, &present);
    show(g, t, &mut shown, &group);
    let mut q = modularity(n, &ends, &group);
    t.set("modularity", q);
    chart.add("modularity", 0, q);
    let mut best = q;
    let mut best_group = group.clone();

    for step in 1..=m {
        let score = edge_betweenness(n, &ends, &present);
        let mut cut: Option<usize> = None;
        for k in 0..m {
            if present[k] {
                let (u, v) = ends[k];
                if score[k] != g.weight(u, v) {
                    g.set_weight(u, v, score[k]);
                }
                if cut.is_none_or(|c| score[k] > score[c] + 1e-9) {
                    cut = Some(k); // the first edge with the highest score
                }
            }
        }
        let cut = cut.unwrap();
        let (u, v) = ends[cut];
        g.mark_edge(u, v, "active");
        present[cut] = false;
        g.mark_edge(u, v, "rejected");

        let split = communities(n, &ends, &present);
        if split != group {
            group = split;
            show(g, t, &mut shown, &group);
            q = modularity(n, &ends, &group);
            t.set("modularity", q);
            if q > best + 1e-9 {
                best = q;
                best_group = group.clone();
            }
        }
        chart.add("modularity", step, q);
    }

    t.note("The split with the highest modularity is the answer");
    show(g, t, &mut shown, &best_group);
    t.set("modularity", best);
    for &(u, v) in &ends {
        g.mark_edge(u, v, if best_group[u] == best_group[v] { "done" } else { "rejected" });
    }
    (best_group, best)
}

pub fn run(input: &Json, t: &Tracer) {
    t.legend("active", "Most crossed");
    t.legend("rejected", "Removed");
    t.legend("done", "Inside a community");
    let mut g = t.graph("g", &input["graph"]);
    let chart = t.plot("modularity", &["modularity"], "edges removed", "modularity");
    girvan_newman(&mut g, &chart, t);
}
