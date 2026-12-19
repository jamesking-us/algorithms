//! Stable matching (Gale-Shapley): free proposers propose in order of preference, and each receiver keeps the best offer so far.

use algoviz::prelude::*;

/// Proposers are nodes 0 to n - 1 of the graph and receivers nodes n to 2n - 1.
///
/// proposer_ranks[p][r] is how proposer p ranks receiver r (1 is the favourite), and
/// receiver_ranks[r][p] how receiver r ranks proposer p. Both are tables on screen.
struct Matchmaking<'a> {
    g: &'a TracedGraph,
    t: &'a Tracer,
    n: usize,
    proposer_ranks: &'a TracedGrid,
    receiver_ranks: &'a TracedGrid,
    choices: Vec<Vec<usize>>,
    next_choice: Vec<usize>,     // how far down their list each proposer has gone
    partner: Vec<Option<usize>>, // the node each node is engaged to, or None
}

impl<'a> Matchmaking<'a> {
    fn new(
        g: &'a TracedGraph,
        t: &'a Tracer,
        proposer_ranks: &'a TracedGrid,
        receiver_ranks: &'a TracedGrid,
    ) -> Matchmaking<'a> {
        let n = g.size() / 2;
        let mut choices = vec![vec![0; n]; n];
        // Each proposer's receivers, favourite first, read off their row of the table.
        for (p, row) in choices.iter_mut().enumerate() {
            for r in 0..n {
                row[(proposer_ranks.value(p, r) - 1) as usize] = r;
            }
        }
        Matchmaking {
            g,
            t,
            n,
            proposer_ranks,
            receiver_ranks,
            choices,
            next_choice: vec![0; n],
            partner: vec![None; g.size()],
        }
    }

    /// Propose until everyone is engaged. Returns each proposer's receiver (0 to n - 1) and the number of proposals.
    fn run(&mut self) -> (Vec<usize>, i64) {
        let mut free = self.t.queue_of("free", "g");
        for p in 0..self.n {
            free.push(p);
        }
        let mut proposals = 0;
        while !free.is_empty() {
            let p = free.pop();
            let r = self.choices[p][self.next_choice[p]]; // the best receiver p has not yet proposed to
            self.next_choice[p] += 1;
            let receiver = self.n + r;
            let rank = self.proposer_ranks.get(p, r);
            self.g.inspect(p, receiver);
            proposals += 1;
            self.t.set("proposals", proposals);
            let offer = self.receiver_ranks.get(r, p);
            let Some(current) = self.partner[receiver] else {
                self.engage(p, r, rank, offer);
                continue;
            };
            let held = self.receiver_ranks.get(r, current);
            if offer < held {
                // The receiver trades up; the proposer left behind is free again and will try their next choice.
                self.partner[current] = None;
                self.g.mark_edge(current, receiver, "rejected");
                self.proposer_ranks.mark(current, r, "rejected");
                self.g.mark_node(current, "idle");
                self.g.clear_value(current);
                free.push(current);
                self.engage(p, r, rank, offer);
            } else {
                self.g.mark_edge(p, receiver, "rejected");
                self.proposer_ranks.mark(p, r, "rejected");
                free.push(p);
            }
        }
        (self.finish(), proposals)
    }

    /// Proposer p and receiver r are engaged, for now. Each node shows how it ranks its partner.
    fn engage(&mut self, p: usize, r: usize, rank: i64, offer: i64) {
        let receiver = self.n + r;
        self.partner[p] = Some(receiver);
        self.partner[receiver] = Some(p);
        self.g.mark_edge(p, receiver, "frontier");
        self.g.mark_node(p, "visited");
        self.g.mark_node(receiver, "visited");
        self.g.set_value(p, rank);
        self.g.set_value(receiver, offer);
    }

    /// Make the engagements final, and add up how each side ranks its partners.
    fn finish(&self) -> Vec<usize> {
        let mut proposer_total = 0;
        let mut receiver_total = 0;
        let mut matched = Vec::new();
        for p in 0..self.n {
            let r = self.partner[p].unwrap() - self.n;
            matched.push(r);
            self.g.mark_edge(p, self.n + r, "path");
            self.proposer_ranks.mark(p, r, "done");
            self.receiver_ranks.mark(r, p, "done");
            self.g.mark_node(p, "done");
            self.g.mark_node(self.n + r, "done");
            proposer_total += self.proposer_ranks.value(p, r);
            receiver_total += self.receiver_ranks.value(r, p);
        }
        self.t.set("proposers' ranks added up", proposer_total);
        self.t.set("receivers' ranks added up", receiver_total);
        matched
    }
}

/// Return each proposer's partner (0 to n - 1) in the proposer-optimal stable matching, and the number of proposals.
fn stable_matching(
    g: &TracedGraph,
    t: &Tracer,
    proposer_ranks: &TracedGrid,
    receiver_ranks: &TracedGrid,
) -> (Vec<usize>, i64) {
    Matchmaking::new(g, t, proposer_ranks, receiver_ranks).run()
}

pub fn run(input: &Json, t: &Tracer) {
    let g = t.graph("g", &input["graph"]);
    let proposer_ranks = t.grid("proposer ranks", &input["proposer_ranks"]);
    let receiver_ranks = t.grid("receiver ranks", &input["receiver_ranks"]);
    stable_matching(&g, t, &proposer_ranks, &receiver_ranks);
}
