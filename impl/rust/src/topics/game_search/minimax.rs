//! Minimax: the value of a game tree when one player maximises the score and the other minimises it.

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
}

struct Minimax<'a> {
    t: &'a Tracer,
    leaves: i64, // how many leaf scores have been looked at
}

impl Minimax<'_> {
    /// The score the game ends with from here if both players always choose their best move.
    fn value(&mut self, game: &mut Game, position: usize, maximizing: bool) -> i64 {
        self.t.enter("minimax", &[("turn", Json::from(if maximizing { "max" } else { "min" }))]);
        let view = game.pool[position].view;
        game.nodes.mark(view, "active");
        let value;
        if game.pool[position].moves.is_empty() {
            value = game.nodes.value(view); // the game ends here, or the look-ahead does: the score is given
            self.leaves += 1;
            self.t.set("leaves evaluated", self.leaves);
        } else {
            let mut best_value = if maximizing { -INFINITY } else { INFINITY };
            for k in 0..game.pool[position].moves.len() {
                let reply = self.value(game, game.pool[position].moves[k], !maximizing);
                if if maximizing { reply > best_value } else { reply < best_value } {
                    best_value = reply;
                    game.pool[position].best = k;
                }
            }
            value = best_value;
            game.nodes.set_value(view, value);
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

/// Evaluate a game tree with Max to move at the root. Returns its value and the best line of play.
fn solve(tree: &Json, depth: i64, t: &Tracer) -> (i64, Vec<usize>) {
    let mut game = Game { nodes: t.nodes("tree", "tree"), pool: Vec::new() };
    let root = game.build(tree, depth, true, None);
    let value = Minimax { t, leaves: 0 }.value(&mut game, root, true);
    let line = best_line(&game, root);
    t.note(format!("Max should play move {}: with best play on both sides the game ends at {value}", line[0] + 1));
    (value, line)
}

pub fn run(input: &Json, t: &Tracer) {
    solve(&input["tree"], input["depth"].as_i64(), t);
}
