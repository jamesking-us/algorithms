//! Chu-Liu/Edmonds: the cheapest set of edges that reaches every node from a root, by choosing and contracting cycles.

use algoviz::prelude::*;

/// An edge of a contracted graph: one of the original edges, with its ends as numbered in that graph.
#[derive(Clone, Copy)]
struct LevelEdge {
    u: usize,
    v: usize,
    w: i64,
    k: usize, // the original edge
}

/// A directed weighted graph, the root, and what the contractions have done to it so far.
/// An edge of a contracted graph is still one of the original edges, with its ends renamed:
/// a node made by contracting a cycle gets a new number from n upwards.
struct Arborescence<'a> {
    g: &'a mut TracedGraph,
    t: &'a Tracer,
    root: usize,
    tail: Vec<usize>,
    head: Vec<usize>,
    original: Vec<i64>,
    state: Vec<String>,       // how each edge is marked
    members: Vec<Vec<usize>>, // the original nodes inside each node, contracted ones included
    taken: Vec<i64>,          // how much has been taken off every edge into each original node
    contractions: usize,
}

impl<'a> Arborescence<'a> {
    fn new(g: &'a mut TracedGraph, t: &'a Tracer, root: usize) -> Arborescence<'a> {
        let n = g.size();
        let mut a = Arborescence {
            t,
            root,
            tail: Vec::new(),
            head: Vec::new(),
            original: Vec::new(),
            state: Vec::new(),
            members: Vec::new(),
            taken: vec![0; n],
            contractions: 0,
            g,
        };
        for edge in a.g.edges() {
            a.tail.push(edge.u);
            a.head.push(edge.v);
            a.original.push(edge.weight as i64);
        }
        a.state = vec!["idle".to_string(); a.original.len()];
        for u in 0..n {
            a.members.push(vec![u]);
        }
        a
    }

    fn paint(&mut self, k: usize, to: &str) {
        if self.state[k] != to {
            self.state[k] = to.to_string();
            self.g.mark_edge(self.tail[k], self.head[k], to);
        }
    }

    fn names(&self, group: &[usize]) -> String {
        let mut group = group.to_vec();
        group.sort();
        let mut text = self.g.label(group[0]).to_string();
        for i in 1..group.len() {
            text += if i + 1 == group.len() { " and " } else { ", " };
            text += self.g.label(group[i]);
        }
        text
    }

    /// The original edges of a cheapest arborescence of this graph, or nothing if some node cannot be reached.
    fn solve(&mut self, nodes: &[usize], edges: &[LevelEdge], depth: usize) -> Option<Vec<usize>> {
        self.t.enter("solve", &[("depth", depth.into()), ("nodes", nodes.len().into())]);
        // Every node but the root takes its cheapest incoming edge (the first, if several tie).
        let mut cheapest: Vec<Option<usize>> = vec![None; self.members.len()]; // an index into `edges`
        for (i, e) in edges.iter().enumerate() {
            if e.v != self.root {
                self.g.inspect(self.tail[e.k], self.head[e.k]);
                if cheapest[e.v].is_none_or(|c| e.w < edges[c].w) {
                    cheapest[e.v] = Some(i);
                }
            }
        }
        for &v in nodes {
            if v == self.root {
                continue;
            }
            let Some(c) = cheapest[v] else {
                self.t.note(format!(
                    "No edge leads into {} from anywhere else, so the root cannot reach it",
                    self.names(&self.members[v])
                ));
                for &x in &self.members[v] {
                    self.g.mark_node(x, "rejected");
                }
                self.t.exit();
                return None;
            };
            self.paint(edges[c].k, "frontier");
        }

        let mut parent = vec![self.root; self.members.len()];
        for &v in nodes {
            if v != self.root {
                parent[v] = edges[cheapest[v].unwrap()].u;
            }
        }
        // The cheapest edge into each node that has one, by node.
        let choice = |v: usize| edges[cheapest[v].unwrap()];
        let cycle = self.find_cycle(nodes, &parent);
        if cycle.is_empty() {
            self.t.exit();
            let mut chosen = Vec::new();
            for &v in nodes {
                if v != self.root {
                    chosen.push(choice(v).k);
                }
            }
            return Some(chosen);
        }

        // Contract the cycle into one new node. An edge entering the cycle at v now costs what it
        // would add to the cycle: its weight less the weight of v's own choice, which it replaces.
        let mut inside = vec![false; self.members.len() + 1];
        let mut group = Vec::new();
        for &v in &cycle {
            inside[v] = true;
            group.extend_from_slice(&self.members[v]);
        }
        self.t.note(format!("The cheapest edges into {} form a cycle: contract it into one node", self.names(&group)));
        for &v in &cycle {
            self.paint(choice(v).k, "active");
        }
        let merged = self.members.len();
        self.members.push(group.clone());
        self.contractions += 1;
        let mut contracted = Vec::new();
        for &e in edges {
            if inside[e.u] && inside[e.v] {
                if self.state[e.k] != "active" {
                    self.paint(e.k, "rejected"); // inside the cycle: it can never be needed
                }
            } else if inside[e.v] {
                let reduced = e.w - choice(e.v).w;
                if reduced != e.w {
                    self.g.set_weight(self.tail[e.k], self.head[e.k], reduced);
                }
                contracted.push(LevelEdge { u: e.u, v: merged, w: reduced, k: e.k });
            } else if inside[e.u] {
                contracted.push(LevelEdge { u: merged, v: e.v, w: e.w, k: e.k });
            } else {
                contracted.push(e);
            }
        }
        for &v in &cycle {
            for i in 0..self.members[v].len() {
                let x = self.members[v][i];
                self.taken[x] += choice(v).w;
                self.g.set_value(x, self.taken[x]);
            }
        }
        let mut rest = Vec::new();
        for &v in nodes {
            if !inside[v] {
                rest.push(v);
            }
        }
        rest.push(merged);

        let Some(mut chosen) = self.solve(&rest, &contracted, depth + 1) else {
            self.t.exit();
            return None;
        };
        // Expand: exactly one chosen edge enters the cycle. At the node where it enters, it
        // replaces that node's own choice; every other edge of the cycle stays.
        let mut head_here = vec![0; self.original.len()];
        for e in edges {
            head_here[e.k] = e.v;
        }
        let entry = *chosen.iter().find(|&&k| inside[head_here[k]]).unwrap();
        let dropped = choice(head_here[entry]).k;
        self.t.note(format!(
            "Expand {}: {} → {} enters it, so {} → {} leaves the cycle",
            self.names(&group),
            self.g.label(self.tail[entry]),
            self.g.label(self.head[entry]),
            self.g.label(self.tail[dropped]),
            self.g.label(self.head[dropped])
        ));
        self.paint(dropped, "rejected");
        self.t.exit();
        for &v in &cycle {
            if choice(v).k != dropped {
                chosen.push(choice(v).k);
            }
        }
        Some(chosen)
    }

    /// Follow each node's chosen edge backwards. Return the nodes of the first cycle met, in edge order, or nothing.
    fn find_cycle(&self, nodes: &[usize], parent: &[usize]) -> Vec<usize> {
        let mut walk: Vec<Option<usize>> = vec![None; self.members.len()]; // which walk first reached each node
        for (number, &start) in nodes.iter().enumerate() {
            let mut v = start;
            while v != self.root && walk[v].is_none() {
                walk[v] = Some(number);
                v = parent[v];
            }
            if v != self.root && walk[v] == Some(number) {
                let mut cycle = vec![v];
                let mut u = parent[v];
                while u != v {
                    cycle.push(u);
                    u = parent[u];
                }
                cycle.reverse();
                return cycle;
            }
        }
        Vec::new()
    }
}

/// Return the edges of a cheapest arborescence, in input order, if there is one, and how many
/// cycles were contracted.
fn min_arborescence(g: &mut TracedGraph, t: &Tracer, root: usize) -> (Option<Vec<usize>>, usize) {
    let mut a = Arborescence::new(g, t, root);
    a.g.mark_node(root, "pivot");
    let mut edges = Vec::new();
    for k in 0..a.original.len() {
        edges.push(LevelEdge { u: a.tail[k], v: a.head[k], w: a.original[k], k });
    }
    let nodes: Vec<usize> = (0..a.g.size()).collect();
    let Some(mut chosen) = a.solve(&nodes, &edges, 0) else {
        return (None, a.contractions);
    };

    // Show the answer on the original weights.
    for u in 0..a.g.size() {
        if a.taken[u] > 0 {
            a.g.clear_value(u);
        }
    }
    for k in 0..a.original.len() {
        if a.g.weight(a.tail[k], a.head[k]) as i64 != a.original[k] {
            a.g.set_weight(a.tail[k], a.head[k], a.original[k]);
        }
    }
    let mut in_answer = vec![false; a.original.len()];
    let mut total = 0;
    for &k in &chosen {
        in_answer[k] = true;
        total += a.original[k];
    }
    for k in 0..a.original.len() {
        if in_answer[k] {
            a.paint(k, "tree");
        } else if a.state[k] != "rejected" {
            a.paint(k, "idle");
        }
    }
    t.set("total weight", total);
    chosen.sort();
    (Some(chosen), a.contractions)
}

pub fn run(input: &Json, t: &Tracer) {
    let mut g = t.graph("g", &input["graph"]);
    min_arborescence(&mut g, t, input["root"].as_usize());
}
