//! Tabu search for maximum cut: always take the best move, even a bad one, but do not undo a recent move.

use algoviz::prelude::*;

const SIDES: [&str; 2] = ["visited", "target"]; // how each side of the cut is coloured
const GAIN: usize = 0; // the table's columns
const TABU: usize = 1;

/// The total weight of the edges whose ends are on different sides.
fn cut_weight(graph: &TracedGraph, side: &[i64]) -> i64 {
    let mut total = 0;
    for e in graph.edges() {
        if side[e.u] != side[e.v] {
            total += e.weight as i64;
        }
    }
    total
}

/// How much the cut would grow if v changed sides: its uncut edges join the cut and its cut edges leave.
fn gain_of(graph: &TracedGraph, side: &[i64], v: usize) -> i64 {
    let mut gain = 0;
    for e in graph.edges() {
        if e.u == v || e.v == v {
            let other = if e.u == v { e.v } else { e.u };
            let w = e.weight as i64;
            gain += if side[other] == side[v] { w } else { -w };
        }
    }
    gain
}

struct TabuSearch<'a> {
    graph: &'a TracedGraph,
    moves: &'a mut TracedGrid, // one row per node: what moving it would gain, and until when it may not move
    chart: &'a TracedPlot,
    t: &'a Tracer,
    side: Vec<i64>,
    cut: i64,
    best: i64,
    best_side: Vec<i64>,
    tabu_until: Vec<i64>, // node v may not move again before iteration tabu_until[v] + 1
}

impl<'a> TabuSearch<'a> {
    fn new(
        graph: &'a TracedGraph,
        moves: &'a mut TracedGrid,
        chart: &'a TracedPlot,
        t: &'a Tracer,
        side: Vec<i64>,
    ) -> TabuSearch<'a> {
        let cut = cut_weight(graph, &side);
        TabuSearch {
            graph,
            moves,
            chart,
            t,
            best_side: side.clone(),
            side,
            cut,
            best: cut,
            tabu_until: vec![0; graph.size()],
        }
    }

    /// The move with the largest gain that is not tabu, or that is tabu but would beat the best cut so far.
    fn choose(&self, iteration: i64) -> Option<usize> {
        let mut chosen = None;
        let mut chosen_gain = 0;
        for v in 0..self.graph.size() {
            let gain = self.moves.get(v, GAIN);
            let tabu = iteration <= self.tabu_until[v];
            // Aspiration: a tabu move is allowed after all if it leads somewhere never reached before.
            let allowed = !tabu || self.cut + gain > self.best;
            if allowed && (chosen.is_none() || gain > chosen_gain) {
                chosen = Some(v);
                chosen_gain = gain;
            }
        }
        chosen
    }

    /// Move v to the other side, update the gains it changes and make moving it back tabu.
    fn flip(&mut self, v: usize, iteration: i64, tenure: i64) {
        self.cut += self.moves.value(v, GAIN);
        self.side[v] = 1 - self.side[v];
        self.graph.mark_node(v, SIDES[self.side[v] as usize]);
        let negated = -self.moves.value(v, GAIN);
        self.moves.set(v, GAIN, negated);
        let g = self.graph;
        for u in g.neighbors(v) {
            let w = g.weight(v, u) as i64;
            // The edge u-v has just joined the cut or left it, and the gain of moving u changes by twice its weight.
            if self.side[u] == self.side[v] {
                g.mark_edge(v, u, "idle");
                let gain = self.moves.value(u, GAIN) + 2 * w;
                self.moves.set(u, GAIN, gain);
            } else {
                g.mark_edge(v, u, "done");
                let gain = self.moves.value(u, GAIN) - 2 * w;
                self.moves.set(u, GAIN, gain);
            }
        }
        if tenure > 0 {
            self.tabu_until[v] = iteration + tenure;
            self.moves.set(v, TABU, self.tabu_until[v]);
            self.moves.mark(v, TABU, "rejected");
        }
    }

    /// Make `iterations` moves and return the sides of the best cut seen.
    fn search(&mut self, iterations: i64, tenure: i64) -> Vec<i64> {
        self.chart.add("cut", 0, self.cut);
        self.chart.add("best", 0, self.best);
        for iteration in 1..=iterations {
            self.t.set("iteration", iteration);
            match self.choose(iteration) {
                None => self.t.note("Every node is tabu: no move is allowed this time"),
                Some(v) => {
                    if iteration <= self.tabu_until[v] {
                        self.t.note(format!(
                            "Moving {} is tabu, but it beats the best cut so far: aspiration allows it",
                            self.graph.label(v)
                        ));
                    } else if self.moves.value(v, GAIN) < 0 {
                        self.t.note(format!(
                            "No move improves the cut. Take the least bad one: move {}",
                            self.graph.label(v)
                        ));
                    }
                    self.flip(v, iteration, tenure);
                    self.t.set("cut", self.cut);
                }
            }
            // Moves made `tenure` iterations ago stop being tabu.
            for u in 0..self.graph.size() {
                if self.tabu_until[u] == iteration {
                    self.moves.clear(u, TABU);
                    self.moves.mark(u, TABU, "idle");
                }
            }
            if self.cut > self.best {
                self.best = self.cut;
                self.best_side = self.side.clone();
                self.t.set("best", self.best);
            }
            self.chart.add("cut", iteration, self.cut);
            self.chart.add("best", iteration, self.best);
        }
        self.best_side.clone()
    }
}

pub fn run(input: &Json, t: &Tracer) {
    let graph = t.graph("graph", &input["graph"]);
    t.legend("visited", "Side 1");
    t.legend("target", "Side 2");
    t.legend("done", "In the cut");
    t.legend("rejected", "Tabu");
    let n = graph.size();
    let side = input["start"].as_i64_vec();
    for v in 0..n {
        graph.mark_node(v, SIDES[side[v] as usize]);
    }
    for e in graph.edges() {
        if side[e.u] != side[e.v] {
            graph.mark_edge(e.u, e.v, "done");
        }
    }
    let labels: Vec<String> = (0..n).map(|v| graph.label(v).to_string()).collect();
    let mut moves = t.table("moves", &labels, &["gain", "tabu until"]);
    for v in 0..n {
        moves.set(v, GAIN, gain_of(&graph, &side, v));
    }
    let chart = t.plot("cut weight", &["cut", "best"], "iteration", "weight");
    let mut search = TabuSearch::new(&graph, &mut moves, &chart, t, side);
    t.set("cut", search.cut);
    t.set("best", search.best);
    let best_side = search.search(input["iterations"].as_i64(), input["tenure"].as_i64());

    if search.cut < search.best {
        t.note("Return to the best cut seen");
        for v in 0..n {
            if best_side[v] != search.side[v] {
                graph.mark_node(v, SIDES[best_side[v] as usize]);
            }
        }
        for e in graph.edges() {
            let was_cut = best_side[e.u] != best_side[e.v];
            if was_cut != (search.side[e.u] != search.side[e.v]) {
                graph.mark_edge(e.u, e.v, if was_cut { "done" } else { "idle" });
            }
        }
    }
    t.set("cut", search.best);
}
