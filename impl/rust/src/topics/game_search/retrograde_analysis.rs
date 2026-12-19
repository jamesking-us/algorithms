//! Retrograde analysis: solve a game graph backwards from the end. A position where the player to
//! move has no move is lost. Working back along the moves, a position with a move to a lost position
//! is won, and a position whose every move leads to a won position is lost; a counter of the moves
//! not yet known to lead to a won position finds those. Positions never labelled are draws: from them
//! neither player can force a result, and play can go on for ever.

use algoviz::prelude::*;

/// For the player to move.
#[derive(Clone, Copy, PartialEq)]
enum Outcome {
    Unknown,
    Won,
    Lost,
}

/// The outcome of every position of the game graph `g`, whose edges are the moves.
fn solve(g: &TracedGraph, t: &Tracer) -> Vec<Outcome> {
    let n = g.size();
    let mut predecessors: Vec<Vec<usize>> = vec![Vec::new(); n]; // the positions with a move to each one
    let mut unresolved = vec![0i64; n]; // moves from each position not yet known to lead to a won position
    for edge in g.edges() {
        predecessors[edge.v].push(edge.u);
        unresolved[edge.u] += 1;
    }
    let mut outcome = vec![Outcome::Unknown; n];
    let mut resolved = t.queue_of("resolved", "game");
    for u in 0..n {
        g.set_value(u, unresolved[u]);
        if unresolved[u] == 0 {
            // no move at all: the player to move has lost
            outcome[u] = Outcome::Lost;
            g.mark_node(u, "rejected");
            resolved.push(u);
        }
    }
    while !resolved.is_empty() {
        let v = resolved.pop();
        for &u in &predecessors[v] {
            if outcome[u] != Outcome::Unknown {
                continue;
            }
            g.inspect(u, v);
            if outcome[v] == Outcome::Lost {
                // u can move to v and leave the opponent lost
                outcome[u] = Outcome::Won;
                g.mark_node(u, "done");
                g.mark_edge(u, v, "path");
                g.clear_value(u);
                resolved.push(u);
            } else {
                // this move hands the opponent a win: one fewer move left to try
                unresolved[u] -= 1;
                g.set_value(u, unresolved[u]);
                if unresolved[u] == 0 {
                    outcome[u] = Outcome::Lost;
                    g.mark_node(u, "rejected");
                    resolved.push(u);
                }
            }
        }
    }
    let mut draws = 0;
    for (u, &result) in outcome.iter().enumerate() {
        if result == Outcome::Unknown {
            g.mark_node(u, "frontier");
            draws += 1;
        }
    }
    if draws > 0 {
        t.note(format!(
            "{draws} positions are never labelled: each keeps a move that avoids losing, so they are draws"
        ));
    } else {
        t.note("Every position is labelled won or lost: this game has no draws");
    }
    outcome
}

pub fn run(input: &Json, t: &Tracer) {
    t.legend("done", "Won for the mover");
    t.legend("rejected", "Lost for the mover");
    t.legend("frontier", "Draw");
    t.legend("path", "Winning move");
    let game = t.graph("game", &input["graph"]);
    solve(&game, t);
}
