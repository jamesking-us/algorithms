//! Alpha-beta pruning: minimax that stops looking at a position once it cannot change the answer.

use algoviz::prelude::*;

const INFINITY: i64 = 1_000_000; // beyond any score in a tree

/// A position in the game: a leaf with a score, or a choice between moves.
struct Position {
    view: Node,        // the node on screen; it holds the position's value once that is known
    moves: Vec<usize>, // the positions one move away, in input order
    best: usize,       // the move the player whose turn it is should choose
}

/// Every position of one game tree, by number, and the nodes that show them.
struct Game {
    nodes: TracedNodes,
    pool: Vec<Position>,
}

impl Game {
    /// Draw the positions described by nested lists `depth` levels deep, under `parent` if there is one.
    fn build(&mut self, tree: &Json, depth: i64, maximizing: bool, parent: Option<usize>) -> usize {
        let leaf = depth == 0;
        let view = self.nodes.create(if leaf { tree.as_i64() } else { 0 });
        self.pool.push(Position { view, moves: Vec::new(), best: 0 });
        let position = self.pool.len() - 1;
        if let Some(parent) = parent {
            let parent_view = self.pool[parent].view;
            let field = self.pool[parent].moves.len().to_string();
            self.nodes.set_child(parent_view, &field, view);
            self.pool[parent].moves.push(position);
        }
        if !leaf {
            self.nodes.note(view, if maximizing { "max" } else { "min" });
            for subtree in tree.as_array() {
                self.build(subtree, depth - 1, !maximizing, Some(position));
            }
        }
        position
    }

    fn count_leaves(&self, position: usize) -> i64 {
        if self.pool[position].moves.is_empty() {
            return 1;
        }
        self.pool[position].moves.iter().map(|&m| self.count_leaves(m)).sum()
    }

    /// Rule out a position and everything below it: none of it will be looked at.
    fn prune(&self, position: usize) {
        self.nodes.mark(self.pool[position].view, "rejected");
        for &m in &self.pool[position].moves {
            self.prune(m);
        }
    }
}

/// A bound as text. The infinities stand for "no bound yet".
fn bound(value: i64) -> String {
    if value >= INFINITY {
        return "+∞".to_string();
    }
    if value <= -INFINITY {
        return "-∞".to_string();
    }
    value.to_string()
}

fn window(alpha: i64, beta: i64) -> String {
    format!("α={} β={}", bound(alpha), bound(beta))
}

struct AlphaBeta<'a> {
    t: &'a Tracer,
    leaves: i64, // how many leaf scores have been looked at
}

impl AlphaBeta<'_> {
    /// The minimax value of a position, exact whenever it lies strictly between alpha and beta.
    ///
    /// Alpha is the score Max can already be sure of from the moves tried on the way down, and
    /// beta the score Min can be sure of. Outside that window only a bound is returned.
    fn value(&mut self, game: &mut Game, position: usize, maximizing: bool, mut alpha: i64, mut beta: i64) -> i64 {
        self.t.enter(
            "alphabeta",
            &[
                ("turn", Json::from(if maximizing { "max" } else { "min" })),
                ("alpha", Json::from(bound(alpha))),
                ("beta", Json::from(bound(beta))),
            ],
        );
        let view = game.pool[position].view;
        game.nodes.mark(view, "active");
        if game.pool[position].moves.is_empty() {
            let score = game.nodes.value(view); // the game ends here, or the look-ahead does: the score is given
            self.leaves += 1;
            self.t.set("leaves evaluated", self.leaves);
            game.nodes.mark(view, "visited");
            self.t.exit();
            return score;
        }

        let low = alpha; // the window on arrival
        let high = beta;
        game.nodes.note(view, window(alpha, beta));
        let mut value = if maximizing { -INFINITY } else { INFINITY };
        let count = game.pool[position].moves.len();
        for k in 0..count {
            let reply = self.value(game, game.pool[position].moves[k], !maximizing, alpha, beta);
            if if maximizing { reply > value } else { reply < value } {
                value = reply;
                game.pool[position].best = k;
                game.nodes.set_value(view, value);
            }
            if maximizing && value > alpha {
                alpha = value;
                game.nodes.note(view, window(alpha, beta));
            }
            if !maximizing && value < beta {
                beta = value;
                game.nodes.note(view, window(alpha, beta));
            }
            if alpha >= beta {
                if k + 1 < count {
                    let other = if maximizing { "Min" } else { "Max" };
                    self.t.note(format!(
                        "beta {} ≤ alpha {}: {other} already has a choice at least as good higher up and will not let play come here. The moves not yet tried are pruned",
                        bound(beta),
                        bound(alpha)
                    ));
                    for rest in k + 1..count {
                        game.prune(game.pool[position].moves[rest]);
                    }
                }
                break;
            }
        }

        // Inside the window the value is exact; at or beyond an edge it is only a bound.
        if value <= low {
            game.nodes.note(view, format!("≤{value}"));
        } else if value >= high {
            game.nodes.note(view, format!("≥{value}"));
        } else {
            game.nodes.note(view, "");
        }
        game.nodes.mark(view, "visited");
        self.t.exit();
        value
    }
}

/// The moves both players choose from the root on, marked as the answer.
fn best_line(game: &Game, root: usize) -> Vec<usize> {
    let mut line = Vec::new();
    let mut position = root;
    game.nodes.mark(game.pool[position].view, "path");
    while !game.pool[position].moves.is_empty() {
        let best = game.pool[position].best;
        line.push(best);
        position = game.pool[position].moves[best];
        game.nodes.mark(game.pool[position].view, "path");
    }
    line
}

/// The minimax value of the root, the best line of play and how many leaves had to be looked at.
type Outcome = (i64, Vec<usize>, i64);

/// Evaluate a game tree with Max to move at the root.
fn solve(tree: &Json, depth: i64, t: &Tracer) -> Outcome {
    let mut game = Game { nodes: t.nodes("tree", "tree"), pool: Vec::new() };
    let root = game.build(tree, depth, true, None);
    let mut search = AlphaBeta { t, leaves: 0 };
    let value = search.value(&mut game, root, true, -INFINITY, INFINITY);
    let line = best_line(&game, root);
    let total = game.count_leaves(root);
    t.note(format!(
        "Max should play move {} for a score of {value}. Alpha-beta looked at {} of the {total} leaves; minimax looks at all {total} and gives the same answer",
        line[0] + 1,
        search.leaves
    ));
    (value, line, search.leaves)
}

pub fn run(input: &Json, t: &Tracer) {
    solve(&input["tree"], input["depth"].as_i64(), t);
}
