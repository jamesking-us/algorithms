//! Stoer-Wagner minimum cut: order the nodes by how tightly each joins the ones before it, then merge the last two.

use algoviz::prelude::*;

/// An undirected weighted graph whose nodes can be merged.
/// Each surviving node stands for a group of the original nodes. `weight[a][b]` is the total
/// weight of the edges between groups a and b, and one of those edges, `carrier[a][b]`, is shown
/// with that total; any others between the two groups are ruled out.
struct Contraction<'a> {
    g: &'a mut TracedGraph,
    tail: Vec<usize>,
    head: Vec<usize>,
    original: Vec<i64>,
    weight: Vec<Vec<i64>>,
    carrier: Vec<Vec<Option<usize>>>, // an edge between the two groups, or None
    members: Vec<Vec<usize>>,
    alive: Vec<bool>,
    shown: Vec<bool>,    // whether the node has a number beside it
    absorbed: Vec<bool>, // whether the edge is ruled out
}

impl<'a> Contraction<'a> {
    fn new(g: &'a mut TracedGraph) -> Contraction<'a> {
        let n = g.size();
        let mut net = Contraction {
            tail: Vec::new(),
            head: Vec::new(),
            original: Vec::new(),
            weight: vec![vec![0; n]; n],
            carrier: vec![vec![None; n]; n],
            members: Vec::new(),
            alive: vec![true; n],
            shown: vec![false; n],
            absorbed: Vec::new(),
            g,
        };
        for edge in net.g.edges() {
            net.tail.push(edge.u);
            net.head.push(edge.v);
            net.original.push(edge.weight as i64);
        }
        for k in 0..net.original.len() {
            let u = net.tail[k];
            let v = net.head[k];
            net.weight[u][v] += net.original[k];
            net.weight[v][u] += net.original[k];
            net.carrier[u][v] = Some(k);
            net.carrier[v][u] = Some(k);
        }
        for u in 0..n {
            net.members.push(vec![u]);
        }
        net.absorbed = vec![false; net.original.len()];
        net
    }

    /// Groups a and b are joined by this total weight: show it on the edge that carries it.
    fn connect(&mut self, a: usize, b: usize, total: i64) {
        self.weight[a][b] = total;
        self.weight[b][a] = total;
        let k = self.carrier[a][b].unwrap();
        self.g.set_weight(self.tail[k], self.head[k], total);
    }

    /// Fold group `gone` into group `keep`: every edge out of `gone` now leaves `keep`.
    fn merge(&mut self, keep: usize, gone: usize) {
        if let Some(k) = self.carrier[keep][gone] {
            self.absorbed[k] = true;
            self.g.mark_edge(self.tail[k], self.head[k], "rejected"); // inside one group now: no cut can use it
        }
        for x in 0..self.g.size() {
            if self.alive[x] && x != keep && x != gone && self.weight[gone][x] > 0 {
                if self.carrier[keep][x].is_none() {
                    self.carrier[keep][x] = self.carrier[gone][x]; // the edge out of `gone` carries on as it is
                    self.carrier[x][keep] = self.carrier[gone][x];
                    self.weight[keep][x] = self.weight[gone][x];
                    self.weight[x][keep] = self.weight[gone][x];
                } else {
                    self.connect(keep, x, self.weight[keep][x] + self.weight[gone][x]);
                    let other = self.carrier[gone][x].unwrap();
                    self.absorbed[other] = true;
                    self.g.mark_edge(self.tail[other], self.head[other], "rejected"); // its weight now counts on the other edge
                }
            }
        }
        self.alive[gone] = false;
        let moved = self.members[gone].clone();
        self.members[keep].extend(moved);
        self.g.mark_node(gone, "rejected");
    }
}

fn names(g: &TracedGraph, group: &[usize]) -> String {
    let mut group = group.to_vec();
    group.sort();
    let mut text = g.label(group[0]).to_string();
    for i in 1..group.len() {
        text += if i + 1 == group.len() { " and " } else { ", " };
        text += g.label(group[i]);
    }
    text
}

struct Phase {
    before: usize, // the second last group added
    last: usize,   // the last group added
    cut: i64,      // the weight joining the last group to all the others: the cut of the phase
}

/// Add the groups one at a time, always the one joined most heavily to those already added.
fn phase(net: &mut Contraction) -> Phase {
    let n = net.g.size();
    let mut added = vec![false; n];
    let mut joined = vec![0; n]; // the weight joining each group to the groups added so far
    let mut remaining = net.alive.iter().filter(|&&a| a).count();
    let mut current = net.alive.iter().position(|&a| a).unwrap();
    let mut before = None;
    loop {
        added[current] = true;
        remaining -= 1;
        net.g.mark_node(current, "visited");
        if remaining == 0 {
            break;
        }
        for x in 0..n {
            if net.alive[x] && !added[x] && net.weight[current][x] > 0 {
                let k = net.carrier[current][x].unwrap();
                net.g.inspect(net.tail[k], net.head[k]);
                joined[x] += net.weight[current][x];
                net.g.set_value(x, joined[x]);
                net.shown[x] = true;
            }
        }
        let mut best: Option<usize> = None;
        for x in 0..n {
            if net.alive[x] && !added[x] && best.is_none_or(|b| joined[x] > joined[b]) {
                best = Some(x);
            }
        }
        before = Some(current);
        current = best.unwrap();
    }
    let before = before.unwrap();
    net.g.mark_node(before, "pivot");
    net.g.mark_node(current, "target");
    Phase { before, last: current, cut: joined[current] }
}

/// Return the weight of a minimum cut and, for each node, whether it is on the first side of it.
fn min_cut(g: &mut TracedGraph, t: &Tracer) -> (i64, Vec<bool>) {
    let mut net = Contraction::new(g);
    let n = net.g.size();
    let mut best = -1;
    let mut side = Vec::new();
    for number in 1..n {
        t.set("phase", number);
        if number > 1 {
            for u in 0..n {
                // wipe the last phase's marks and numbers
                if net.alive[u] {
                    net.g.mark_node(u, "idle");
                    if net.shown[u] {
                        net.shown[u] = false;
                        net.g.clear_value(u);
                    }
                }
            }
        }
        let result = phase(&mut net);
        t.set("cut of the phase", result.cut);
        t.note(format!(
            "Cut of the phase: {} against the rest, weight {}",
            names(net.g, &net.members[result.last]),
            result.cut
        ));
        if best == -1 || result.cut < best {
            best = result.cut;
            side = net.members[result.last].clone();
            t.set("best cut", best);
        }
        net.merge(result.before, result.last);
    }

    // Show the best cut on the original graph.
    let mut on_side = vec![false; n];
    for &u in &side {
        on_side[u] = true;
    }
    for u in 0..n {
        if net.shown[u] {
            net.g.clear_value(u);
        }
        net.g.mark_node(u, if on_side[u] { "visited" } else { "idle" });
    }
    for k in 0..net.original.len() {
        let u = net.tail[k];
        let v = net.head[k];
        if net.g.weight(u, v) as i64 != net.original[k] {
            net.g.set_weight(u, v, net.original[k]);
        }
        if on_side[u] != on_side[v] {
            net.g.mark_edge(u, v, "target");
        } else if net.absorbed[k] {
            net.g.mark_edge(u, v, "idle");
        }
    }
    if n > 1 {
        t.note(format!(
            "The lightest cut of any phase is a minimum cut: {} against the rest, weight {}",
            names(net.g, &side),
            best
        ));
    }
    (best, on_side)
}

pub fn run(input: &Json, t: &Tracer) {
    let mut g = t.graph("g", &input["graph"]);
    min_cut(&mut g, t);
}
