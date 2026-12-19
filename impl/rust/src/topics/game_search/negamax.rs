//! Negamax with iterative deepening: alpha-beta search written once for both players, run deeper and deeper.

use algoviz::prelude::*;

const INFINITY: i64 = 1_000_000; // beyond any score in a tree

/// A position in the game. `score` is from Max's point of view: the final score where the game
/// ends, and elsewhere an estimate, used when the search has to stop there.
struct Position {
    view: Node, // the node on screen; it holds the position's value for the player to move
    score: i64,
    max_to_move: bool,
    moves: Vec<usize>, // the positions one move away, in input order
    order: Vec<usize>, // the order in which to try the moves: the best of the last pass first
    best: usize,       // the move found best by the last search of this position
    touched: bool,     // whether the last pass changed the node on screen
}

/// Every position of one game tree, by number, and the nodes that show them.
struct Game {
    nodes: TracedNodes,
    pool: Vec<Position>,
}

impl Game {
    /// Draw a position and everything below it. A node shows its value once searched, and 0 until then.
    fn build(&mut self, spec: &Json, max_to_move: bool, parent: Option<usize>) -> usize {
        let leaf = spec["moves"].is_empty();
        let score = spec["score"].as_i64();
        let view = self.nodes.create(if leaf { score } else { 0 });
        self.pool.push(Position {
            view,
            score,
            max_to_move,
            moves: Vec::new(),
            order: Vec::new(),
            best: 0,
            touched: false,
        });
        let position = self.pool.len() - 1;
        if let Some(parent) = parent {
            let parent_view = self.pool[parent].view;
            let field = self.pool[parent].moves.len().to_string();
            self.nodes.set_child(parent_view, &field, view);
            self.pool[parent].moves.push(position);
        }
        self.nodes.note(view, if max_to_move { "Max" } else { "Min" });
        for (k, m) in spec["moves"].as_array().iter().enumerate() {
            self.build(m, !max_to_move, Some(position));
            self.pool[position].order.push(k);
        }
        position
    }

    /// Rule out a position and everything below it in this pass.
    fn prune(&mut self, position: usize) {
        self.nodes.mark(self.pool[position].view, "rejected");
        self.pool[position].touched = true;
        for k in 0..self.pool[position].moves.len() {
            self.prune(self.pool[position].moves[k]);
        }
    }

    /// Clear what the last pass left on screen.
    fn reset(&mut self, position: usize) {
        if self.pool[position].touched {
            let view = self.pool[position].view;
            self.nodes.mark(view, "idle");
            if !self.pool[position].moves.is_empty() {
                self.nodes.set_value(view, 0);
            } else {
                self.nodes.set_value(view, self.pool[position].score);
            }
            self.pool[position].touched = false;
        }
        for k in 0..self.pool[position].moves.len() {
            self.reset(self.pool[position].moves[k]);
        }
    }

    /// Forget what earlier passes learned about the order of moves.
    fn unordered(&mut self, position: usize) {
        self.pool[position].order = (0..self.pool[position].moves.len()).collect();
        for k in 0..self.pool[position].moves.len() {
            self.unordered(self.pool[position].moves[k]);
        }
    }
}

fn bound(value: i64) -> String {
    if value >= INFINITY {
        return "+∞".to_string();
    }
    if value <= -INFINITY {
        return "-∞".to_string();
    }
    value.to_string()
}

struct Negamax<'a> {
    t: &'a Tracer,
    searched: i64, // positions looked at, over all passes
}

impl Negamax<'_> {
    /// The value of a position for the player to move, looking `depth` moves ahead.
    ///
    /// Both players maximise their own value, and one player's gain is the other's loss, so a
    /// move is worth to the mover the negative of what the position after it is worth to the
    /// opponent. As in alpha-beta, the result is exact when it lies strictly between alpha and beta.
    fn value(&mut self, game: &mut Game, position: usize, depth: i64, mut alpha: i64, beta: i64) -> i64 {
        self.t.enter(
            "negamax",
            &[("depth", Json::from(depth)), ("alpha", Json::from(bound(alpha))), ("beta", Json::from(bound(beta)))],
        );
        let view = game.pool[position].view;
        game.nodes.mark(view, "active");
        game.pool[position].touched = true;
        self.searched += 1;
        let sign = if game.pool[position].max_to_move { 1 } else { -1 };
        if game.pool[position].moves.is_empty() || depth == 0 {
            let value = sign * game.pool[position].score; // the game is over, or the look-ahead is: use the score or the estimate
            game.nodes.set_value(view, value);
            game.nodes.mark(view, if game.pool[position].moves.is_empty() { "visited" } else { "frontier" });
            self.t.exit();
            return value;
        }

        let mut value = -INFINITY;
        let count = game.pool[position].order.len();
        for tried in 0..count {
            let k = game.pool[position].order[tried];
            let reply = -self.value(game, game.pool[position].moves[k], depth - 1, -beta, -alpha);
            if reply > value {
                value = reply;
                game.pool[position].best = k;
                game.nodes.set_value(view, value);
            }
            alpha = alpha.max(value);
            if alpha >= beta {
                if tried + 1 < count {
                    self.t.note(format!(
                        "{} ≥ beta {}: the opponent will not allow this. The other moves are pruned",
                        bound(value),
                        bound(beta)
                    ));
                    for rest in tried + 1..count {
                        let m = game.pool[position].moves[game.pool[position].order[rest]];
                        game.prune(m);
                    }
                }
                break;
            }
        }
        // Next time, try the best move first and the others in the order they had.
        let best = game.pool[position].best;
        let mut order = vec![best];
        for &k in &game.pool[position].order {
            if k != best {
                order.push(k);
            }
        }
        game.pool[position].order = order;
        game.nodes.mark(view, "visited");
        self.t.exit();
        value
    }
}

/// The moves both players choose from the root on, as far as the last pass looked, marked as the answer.
fn best_line(game: &Game, root: usize, depth: i64) -> Vec<usize> {
    let mut line = Vec::new();
    let mut position = root;
    game.nodes.mark(game.pool[position].view, "path");
    while !game.pool[position].moves.is_empty() && (line.len() as i64) < depth {
        let best = game.pool[position].best;
        line.push(best);
        position = game.pool[position].moves[best];
        game.nodes.mark(game.pool[position].view, "path");
    }
    line
}

struct Outcome {
    value: i64, // the value of the root for Max
    cost: i64,  // the positions the last pass looked at
}

/// Search to depth 1, then 2, and so on to `max_depth`. Each pass tries first the moves the last one found best.
fn iterative_deepening(game: &mut Game, root: usize, max_depth: i64, passes: &mut TracedGrid, t: &Tracer) -> Outcome {
    let mut search = Negamax { t, searched: 0 };
    let mut value = 0;
    let mut cost = 0;
    for depth in 1..=max_depth {
        if depth > 1 {
            game.reset(root);
            t.note("Search again, one move deeper. Every position tries the best move of the last pass first");
        }
        t.set("depth limit", depth);
        let before = search.searched;
        value = search.value(game, root, depth, -INFINITY, INFINITY);
        cost = search.searched - before;
        passes.set(depth - 1, 0, value);
        passes.set(depth - 1, 1, game.pool[root].best + 1);
        passes.set(depth - 1, 2, cost);
    }
    Outcome { value, cost }
}

/// Search a game tree with Max to move at the root.
fn solve(tree: &Json, max_depth: i64, t: &Tracer) {
    let mut game = Game { nodes: t.nodes("tree", "tree"), pool: Vec::new() };
    let root = game.build(tree, true, None);
    let labels: Vec<String> = (1..=max_depth).map(|d| format!("depth {d}")).collect();
    let mut passes = t.table("passes", &labels, &["value", "move", "positions"]);
    let outcome = iterative_deepening(&mut game, root, max_depth, &mut passes, t);
    let line = best_line(&game, root, max_depth);

    // The deepest pass once more, with every move list in input order, not recorded: what the ordering saved.
    t.pause();
    game.unordered(root);
    let mut plain = Negamax { t, searched: 0 };
    plain.value(&mut game, root, max_depth, -INFINITY, INFINITY);
    t.resume();
    t.note(format!("Max plays move {} for {}", line[0] + 1, outcome.value));
    if outcome.cost <= plain.searched {
        t.note(format!(
            "With the best moves of the earlier passes first, the depth {max_depth} pass looked at {} positions; with the moves in input order it would have looked at {}",
            outcome.cost, plain.searched
        ));
    } else {
        t.note(format!(
            "The depth {max_depth} pass looked at {} positions, more than the {} it would have needed with the moves in input order: the shallower passes put a bad move first",
            outcome.cost, plain.searched
        ));
    }
}

pub fn run(input: &Json, t: &Tracer) {
    solve(&input["tree"], input["depth"].as_i64(), t);
}
