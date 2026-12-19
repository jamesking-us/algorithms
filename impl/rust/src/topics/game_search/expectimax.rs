//! Expectimax: the value of a game tree in which some moves are made by chance, not by an opponent.

use algoviz::prelude::*;

const INFINITY: f64 = 1_000_000.0; // beyond any score in a tree

/// The positions of a game tree, numbered in the order they are drawn: each parent before its children.
///
/// `levels` says who moves at each depth: "max", "min" or "chance". Below the last level are the
/// leaves, which hold the scores the game can end with.
struct GameTree {
    kind: Vec<String>,      // who moves at each position; "leaf" where the game ends
    score: Vec<i64>,        // the score at each leaf (0 elsewhere)
    moves: Vec<Vec<usize>>, // the positions one move away, in input order
    levels: Vec<String>,
    x: Vec<f64>, // where each position is drawn
    y: Vec<f64>,
    leaves: i64,
}

impl GameTree {
    fn new(tree: &Json, levels: Vec<String>) -> GameTree {
        let mut game = GameTree {
            kind: Vec::new(),
            score: Vec::new(),
            moves: Vec::new(),
            levels,
            x: Vec::new(),
            y: Vec::new(),
            leaves: 0,
        };
        game.add(tree, 0);
        game
    }

    /// The tree in the standard graph shape. Leaves are labelled with their scores, the others with who moves.
    fn drawing(&self) -> Json {
        let mut nodes = Vec::new();
        let mut edges = Vec::new();
        for position in 0..self.kind.len() {
            let x = 0.05 + 0.9 * (self.x[position] + 0.5) / self.leaves as f64;
            let label = if self.kind[position] == "leaf" {
                self.score[position].to_string()
            } else {
                self.kind[position].clone()
            };
            nodes.push(Json::object(vec![
                ("label", Json::from(label)),
                ("x", Json::from(x)),
                ("y", Json::from(self.y[position])),
            ]));
            for &m in &self.moves[position] {
                edges.push(Json::from(vec![position, m]));
            }
        }
        Json::object(vec![("directed", Json::from(true)), ("nodes", Json::Array(nodes)), ("edges", Json::Array(edges))])
    }

    fn add(&mut self, tree: &Json, depth: usize) -> usize {
        let position = self.kind.len();
        let last = self.levels.len();
        self.kind.push(if depth == last { "leaf".to_string() } else { self.levels[depth].clone() });
        self.score.push(if depth == last { tree.as_i64() } else { 0 });
        self.moves.push(Vec::new());
        self.x.push(0.0);
        self.y.push(0.08 + 0.84 * depth as f64 / last as f64);
        if depth == last {
            self.x[position] = self.leaves as f64; // leaves side by side; rescaled once all are counted
            self.leaves += 1;
            return position;
        }
        for subtree in tree.as_array() {
            let m = self.add(subtree, depth + 1);
            self.moves[position].push(m);
        }
        // A parent sits midway over its first and last child.
        let first = self.moves[position][0];
        let end = self.moves[position][self.moves[position].len() - 1];
        self.x[position] = (self.x[first] + self.x[end]) / 2.0;
        position
    }
}

/// A value rounded to two decimals, without trailing zeros: 5.5, 4.33, 6.
fn shown(value: f64) -> String {
    let hundredths = if value < 0.0 { (-value * 100.0 + 0.5) as i64 } else { (value * 100.0 + 0.5) as i64 };
    let sign = if value < 0.0 && hundredths > 0 { "-" } else { "" };
    let whole = hundredths / 100;
    let rest = hundredths % 100;
    if rest == 0 {
        return format!("{sign}{whole}");
    }
    if rest % 10 == 0 {
        return format!("{sign}{whole}.{}", rest / 10);
    }
    format!("{sign}{whole}.{}{}", rest / 10, rest % 10)
}

struct Expectimax<'a> {
    best: Vec<usize>, // the move chosen at each max or min position
    game: &'a GameTree,
    graph: &'a TracedGraph,
    table: &'a mut TracedGrid, // the value of each move at the root, filled in as it is found
}

impl Expectimax<'_> {
    /// The score expected from here when Max and Min choose their best moves and chance moves are fair dice.
    fn value(&mut self, position: usize) -> f64 {
        let graph = self.graph;
        let game = self.game;
        graph.mark_node(position, "active");
        let kind = game.kind[position].as_str();
        let value;
        if kind == "leaf" {
            value = game.score[position] as f64;
        } else if kind == "chance" {
            let mut total = 0.0;
            for outcome in graph.neighbors(position) {
                total += self.value(outcome);
            }
            // Every outcome is equally likely, so the expected score is the average.
            value = total / game.moves[position].len() as f64;
        } else {
            let mut best_value = if kind == "max" { -INFINITY } else { INFINITY };
            for (k, m) in graph.neighbors(position).enumerate() {
                let reply = self.value(m);
                if position == 0 {
                    self.table.set_real(k, 0, reply);
                }
                if if kind == "max" { reply > best_value } else { reply < best_value } {
                    best_value = reply;
                    self.best[position] = k;
                }
            }
            value = best_value;
        }
        if kind != "leaf" {
            graph.set_value(position, value);
        }
        graph.mark_node(position, "visited");
        value
    }
}

/// Minimax on the same tree: every chance move is assumed to go as badly for Max as it can.
fn worst_case(game: &GameTree, position: usize) -> f64 {
    let kind = game.kind[position].as_str();
    if kind == "leaf" {
        return game.score[position] as f64;
    }
    let mut value = if kind != "max" { INFINITY } else { -INFINITY };
    for &m in &game.moves[position] {
        let reply = worst_case(game, m);
        if if kind == "max" { reply > value } else { reply < value } {
            value = reply;
        }
    }
    value
}

fn chance_label(outcomes: usize) -> String {
    format!("1/{outcomes}")
}

/// Evaluate the tree with Max to move at the root, by expectimax and, for comparison, by minimax.
fn solve(tree: &Json, levels: Vec<String>, t: &Tracer) {
    let game = GameTree::new(tree, levels);
    let graph = t.graph("tree", &game.drawing());
    for position in 0..game.kind.len() {
        if game.kind[position] == "chance" {
            for &outcome in &game.moves[position] {
                graph.label_edge(position, outcome, &chance_label(game.moves[position].len()));
            }
        }
    }
    let root_moves = &game.moves[0];
    let labels: Vec<String> = (0..root_moves.len()).map(|k| format!("move {}", k + 1)).collect();
    let mut table = t.table("root moves", &labels, &["expectimax", "minimax"]);

    let mut search = Expectimax { best: vec![0; game.kind.len()], game: &game, graph: &graph, table: &mut table };
    let expected = search.value(0);
    let choice = search.best[0];

    // The same tree under minimax: the chance outcomes are treated as an opponent's choices.
    let mut cautious = 0;
    let mut sure = -INFINITY;
    for (k, &m) in root_moves.iter().enumerate() {
        let guaranteed = worst_case(&game, m);
        table.set_real(k, 1, guaranteed);
        if guaranteed > sure {
            sure = guaranteed;
            cautious = k;
        }
    }

    table.mark(choice, 0, "path");
    table.mark(cautious, 1, "path");
    graph.mark_node(0, "path");
    graph.mark_edge(0, root_moves[choice], "path");
    graph.mark_node(root_moves[choice], "path");
    if choice == cautious {
        t.note(format!(
            "Both agree on move {}: it has the best average, {}, and the best guaranteed score, {}",
            choice + 1,
            shown(expected),
            shown(sure)
        ));
    } else {
        t.note(format!(
            "Expectimax plays move {} for an average of {}. Minimax, which expects the worst from every roll, would play move {} for a sure {}",
            choice + 1,
            shown(expected),
            cautious + 1,
            shown(sure)
        ));
    }
}

pub fn run(input: &Json, t: &Tracer) {
    solve(&input["tree"], input["levels"].as_string_vec(), t);
}
