//! Yen's algorithm: the k cheapest loopless paths from a source to a target, each new one a detour from one found before.

use algoviz::prelude::*;

const INFINITE: f64 = f64::INFINITY;

/// Dijkstra's algorithm on what is left of the graph: the cheapest path from source to target, or an empty list if
/// there is none. The next node to settle is the unsettled one with the smallest distance, the lower number on a tie.
fn cheapest_path(
    g: &TracedGraph,
    source: usize,
    target: usize,
    removed_node: &[bool],
    removed_edge: &[Vec<bool>],
) -> Vec<usize> {
    let n = g.size();
    let mut dist = vec![INFINITE; n];
    let mut parent = vec![0; n];
    let mut done = vec![false; n];
    dist[source] = 0.0;
    loop {
        let mut u: Option<usize> = None;
        for v in 0..n {
            if !done[v] && !removed_node[v] && dist[v] < INFINITE && u.is_none_or(|u| dist[v] < dist[u]) {
                u = Some(v);
            }
        }
        let Some(u) = u else { break };
        if u == target {
            break;
        }
        done[u] = true;
        for v in g.neighbors(u) {
            if removed_node[v] || removed_edge[u][v] {
                continue;
            }
            let candidate = dist[u] + g.weight(u, v);
            if candidate < dist[v] {
                dist[v] = candidate;
                parent[v] = u;
            }
        }
    }
    if dist[target] == INFINITE {
        return Vec::new();
    }
    let mut path = vec![target];
    while *path.last().unwrap() != source {
        path.push(parent[*path.last().unwrap()]);
    }
    path.reverse();
    path
}

fn path_cost(g: &TracedGraph, path: &[usize]) -> i64 {
    let mut total = 0.0;
    for i in 0..path.len().saturating_sub(1) {
        total += g.weight(path[i], path[i + 1]);
    }
    total as i64
}

/// The path as its node labels, e.g. "C-E-F-H (cost 5)".
fn describe(g: &TracedGraph, path: &[usize]) -> String {
    let mut text = String::new();
    for (i, &u) in path.iter().enumerate() {
        if i > 0 {
            text += "-";
        }
        text += g.label(u);
    }
    format!("{text} (cost {})", path_cost(g, path))
}

struct Yen<'a> {
    g: &'a TracedGraph,
    t: &'a Tracer,
    found: Vec<Vec<usize>>,      // the paths found so far, cheapest first
    candidates: Vec<Vec<usize>>, // every candidate ever offered, in order: its number is its place here
    queue: TracedPriorityQueue<usize>,
    in_found: Vec<Vec<bool>>, // edges on a path found so far
}

impl<'a> Yen<'a> {
    fn new(g: &'a TracedGraph, t: &'a Tracer) -> Yen<'a> {
        Yen {
            g,
            t,
            found: Vec::new(),
            candidates: Vec::new(),
            queue: t.priority_queue("candidates"),
            in_found: vec![vec![false; g.size()]; g.size()],
        }
    }

    fn accept(&mut self, path: Vec<usize>) {
        for i in 0..path.len().saturating_sub(1) {
            self.in_found[path[i]][path[i + 1]] = true;
            if !self.g.directed() {
                self.in_found[path[i + 1]][path[i]] = true;
            }
            self.g.mark_edge(path[i], path[i + 1], "path");
        }
        self.t.set(format!("path {}", self.found.len() + 1), describe(self.g, &path));
        self.found.push(path);
    }

    /// Put an edge back as it was: part of a path found, or plain.
    fn restore(&self, u: usize, v: usize) {
        self.g.mark_edge(u, v, if self.in_found[u][v] { "path" } else { "idle" });
    }

    /// Leave the previous path at its node i, and find the cheapest way to the target that is not a path found already.
    fn spur(&mut self, previous: &[usize], i: usize, target: usize) {
        let g = self.g;
        let n = g.size();
        let root = &previous[..=i];
        let spur_node = previous[i];
        let mut removed_node = vec![false; n];
        let mut removed_edge = vec![vec![false; n]; n];
        // The root path may not be crossed again, and no found path that shares the root may be followed onwards.
        for k in 0..i {
            removed_node[root[k]] = true;
        }
        for path in &self.found {
            if path.len() > i + 1 && path[..=i] == *root {
                removed_edge[path[i]][path[i + 1]] = true;
            }
        }

        g.mark_node(spur_node, "pivot");
        for k in 0..i {
            g.mark_node(root[k], "rejected");
            g.mark_edge(root[k], root[k + 1], "tree");
        }
        let mut removed = Vec::new();
        for u in 0..n {
            for v in 0..n {
                if removed_edge[u][v] {
                    removed.push((u, v));
                }
            }
        }
        for &(u, v) in &removed {
            g.mark_edge(u, v, "rejected");
        }

        let detour = cheapest_path(g, spur_node, target, &removed_node, &removed_edge);
        if !detour.is_empty() {
            for k in 0..detour.len() - 1 {
                g.mark_edge(detour[k], detour[k + 1], "frontier");
            }
            let mut whole = root[..root.len() - 1].to_vec();
            whole.extend_from_slice(&detour);
            if self.candidates.contains(&whole) {
                self.t.note(format!(
                    "Spur from {} gives {} again: it is already a candidate",
                    g.label(spur_node),
                    describe(g, &whole)
                ));
            } else {
                let cost = path_cost(g, &whole);
                let text = describe(g, &whole);
                self.candidates.push(whole);
                self.queue.push(self.candidates.len(), cost);
                self.t.note(format!(
                    "Spur from {}: candidate {} is {}",
                    g.label(spur_node),
                    self.candidates.len(),
                    text
                ));
            }
            for k in 0..detour.len() - 1 {
                self.restore(detour[k], detour[k + 1]);
            }
        } else {
            self.t.note(format!(
                "Spur from {}: with those edges removed the target cannot be reached",
                g.label(spur_node)
            ));
        }

        for &(u, v) in &removed {
            self.restore(u, v);
        }
        for k in 0..i {
            g.mark_node(root[k], "idle");
            self.restore(root[k], root[k + 1]);
        }
        g.mark_node(spur_node, "idle");
    }
}

/// Return up to k loopless paths from source to target, cheapest first.
fn yen(g: &TracedGraph, t: &Tracer, source: usize, target: usize, k: usize) -> Vec<Vec<usize>> {
    let mut search = Yen::new(g, t);
    g.mark_node(target, "target");
    let nothing_removed = vec![false; g.size()];
    let no_edge_removed = vec![vec![false; g.size()]; g.size()];
    let first = cheapest_path(g, source, target, &nothing_removed, &no_edge_removed);
    if first.is_empty() {
        t.note("The target cannot be reached at all");
        return Vec::new();
    }
    search.accept(first);
    while search.found.len() < k {
        let previous = search.found.last().unwrap().clone();
        for i in 0..previous.len() - 1 {
            search.spur(&previous, i, target);
        }
        if search.queue.is_empty() {
            t.note(format!("No candidates are left: there are only {} loopless paths", search.found.len()));
            break;
        }
        let best = search.queue.pop();
        let path = search.candidates[best - 1].clone();
        search.accept(path);
    }
    search.found
}

pub fn run(input: &Json, t: &Tracer) {
    t.legend("pivot", "Spur node");
    t.legend("tree", "Root path");
    t.legend("rejected", "Removed");
    t.legend("frontier", "Detour");
    t.legend("path", "Path found");
    let g = t.graph("g", &input["graph"]);
    yen(&g, t, input["source"].as_usize(), input["target"].as_usize(), input["k"].as_usize());
}
