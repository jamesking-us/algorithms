//! Bron-Kerbosch with pivoting: list every maximal clique of an undirected graph.

use algoviz::prelude::*;

/// The recursive search. Sets of nodes are vectors in increasing node order.
struct CliqueFinder<'a> {
    g: &'a TracedGraph,
    t: &'a Tracer,
    found: TracedText,
    adjacent: Vec<Vec<bool>>,
    shown: Vec<&'static str>, // the mark each node has on screen
    cliques: Vec<Vec<usize>>,
}

impl<'a> CliqueFinder<'a> {
    fn new(g: &'a TracedGraph, t: &'a Tracer, found: TracedText) -> CliqueFinder<'a> {
        let mut adjacent = vec![vec![false; g.size()]; g.size()];
        for e in g.edges() {
            adjacent[e.u][e.v] = true;
            adjacent[e.v][e.u] = true;
        }
        CliqueFinder { g, t, found, adjacent, shown: vec!["idle"; g.size()], cliques: Vec::new() }
    }

    /// Report every maximal clique that contains all of R, some of P and none of X.
    ///
    /// R is a clique; P holds the nodes that could extend it and X those that could too but whose
    /// cliques have all been reported already.
    fn expand(&mut self, r: &[usize], mut p: Vec<usize>, mut x: Vec<usize>) {
        self.t.enter(
            "expand",
            &[("R", self.names(r).into()), ("P", self.names(&p).into()), ("X", self.names(&x).into())],
        );
        if p.is_empty() && x.is_empty() {
            self.show(r, &p, &x, None);
            self.cliques.push(r.to_vec());
            for &v in r {
                self.g.mark_node(v, "done");
                self.shown[v] = "done";
            }
            let mut text = String::from("{");
            for (i, &v) in r.iter().enumerate() {
                text += if i > 0 { "," } else { "" };
                text += self.g.label(v);
            }
            self.found.append(&(text + "} "));
        } else if p.is_empty() {
            self.show(r, &p, &x, None); // everything that could extend R is in X: these cliques were reported already
        } else {
            let pivot = self.choose_pivot(&p, &x);
            self.show(r, &p, &x, Some(pivot));
            // Every maximal clique contains the pivot or one of its non-neighbours, so branching on those is enough.
            let mut branches = Vec::new();
            for &v in &p {
                if !self.adjacent[pivot][v] {
                    branches.push(v);
                }
            }
            for v in branches {
                let mut next_r = r.to_vec();
                next_r.push(v);
                next_r.sort();
                let mut next_p = Vec::new();
                for &w in &p {
                    if self.adjacent[v][w] {
                        next_p.push(w);
                    }
                }
                let mut next_x = Vec::new();
                for &w in &x {
                    if self.adjacent[v][w] {
                        next_x.push(w);
                    }
                }
                self.expand(&next_r, next_p, next_x);
                let at = p.iter().position(|&w| w == v).unwrap();
                p.remove(at);
                x.push(v);
                x.sort();
                self.show(r, &p, &x, Some(pivot));
            }
        }
        self.t.exit();
    }

    /// Colour the nodes of R, P and X and the pivot, changing only the marks that differ.
    fn show(&mut self, r: &[usize], p: &[usize], x: &[usize], pivot: Option<usize>) {
        for v in 0..self.g.size() {
            let state = if Some(v) == pivot {
                "pivot"
            } else if r.contains(&v) {
                "path"
            } else if p.contains(&v) {
                "frontier"
            } else if x.contains(&v) {
                "rejected"
            } else {
                "idle"
            };
            if self.shown[v] != state {
                self.shown[v] = state;
                self.g.mark_node(v, state);
            }
        }
    }

    fn names(&self, nodes: &[usize]) -> String {
        let mut text = String::from("{");
        for (i, &v) in nodes.iter().enumerate() {
            text += if i > 0 { ", " } else { "" };
            text += self.g.label(v);
        }
        text + "}"
    }

    /// The node of P or X with the most neighbours in P (the first in node order on a tie).
    fn choose_pivot(&self, p: &[usize], x: &[usize]) -> usize {
        let mut candidates = p.to_vec();
        candidates.extend_from_slice(x);
        candidates.sort();
        let mut pivot = 0;
        let mut most = -1;
        for &u in &candidates {
            let mut count = 0;
            for &v in p {
                if self.adjacent[u][v] {
                    count += 1;
                }
            }
            if count > most {
                pivot = u;
                most = count;
            }
        }
        pivot
    }
}

/// Return every maximal clique, each as a list of nodes in increasing order, in the order they are found.
fn maximal_cliques(g: &TracedGraph, t: &Tracer) -> Vec<Vec<usize>> {
    let found = t.text("cliques", "");
    let mut finder = CliqueFinder::new(g, t, found);
    let all: Vec<usize> = (0..g.size()).collect();
    finder.expand(&[], all, Vec::new());
    finder.cliques
}

pub fn run(input: &Json, t: &Tracer) {
    t.legend("path", "In R (the clique)");
    t.legend("frontier", "In P (candidates)");
    t.legend("rejected", "In X (excluded)");
    t.legend("done", "Maximal clique");
    let g = t.graph("g", &input["graph"]);
    maximal_cliques(&g, t);
}
