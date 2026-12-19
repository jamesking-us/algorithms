//! Tree search with a policy prior (PUCT): Monte Carlo tree search in which every move comes with a prior
//! probability, and the rule that picks which move to look at next weighs that prior against what the search
//! has found so far. The priors here are given in the input; in a real system a policy network supplies them.

use algoviz::prelude::*;

/// Newton's method, written out so that every language computes the same digits: start above the root and
/// step down until the steps stop getting smaller.
fn square_root(x: f64) -> f64 {
    if x <= 0.0 {
        return 0.0;
    }
    let mut root = if x > 1.0 { x } else { 1.0 };
    loop {
        let closer = 0.5 * (root + x / root);
        if closer >= root {
            return root;
        }
        root = closer;
    }
}

/// A number between 0 and 1 to two decimal places.
fn two_places(value: f64) -> String {
    let hundredths = (value * 100.0 + 0.5) as i64;
    format!("{}.{}{}", hundredths / 100, hundredths / 10 % 10, hundredths % 10)
}

/// A puzzle as a tree of moves. Node 0 is the start. Every other node is the position after one more move
/// and carries the prior probability of that move; a node with no moves is a finished line and carries its
/// score, between 0 and 1.
struct Puzzle {
    parent: Vec<i64>,
    name: Vec<String>,
    prior: Vec<f64>,
    score: Vec<f64>,
    moves: Vec<Vec<usize>>,
}

impl Puzzle {
    fn new(nodes: &Json) -> Puzzle {
        let mut puzzle =
            Puzzle { parent: Vec::new(), name: Vec::new(), prior: Vec::new(), score: Vec::new(), moves: Vec::new() };
        for node in nodes.as_array() {
            puzzle.parent.push(node["parent"].as_i64());
            puzzle.name.push(node["move"].as_str().to_string());
            puzzle.prior.push(node["prior"].as_f64());
            puzzle.score.push(node["score"].as_f64());
        }
        puzzle.moves = vec![Vec::new(); puzzle.parent.len()];
        for node in 1..puzzle.parent.len() {
            let parent = puzzle.parent[node] as usize;
            puzzle.moves[parent].push(node);
        }
        puzzle
    }

    /// The best score reachable from a node and the moves that reach it, by trying every line.
    fn best_line(&self, node: usize) -> (f64, Vec<usize>) {
        if self.moves[node].is_empty() {
            return (self.score[node], Vec::new());
        }
        let mut best_score = -1.0;
        let mut best = Vec::new();
        for &mv in &self.moves[node] {
            let (reached, line) = self.best_line(mv);
            if reached > best_score {
                best_score = reached;
                best = vec![mv];
                best.extend(line);
            }
        }
        (best_score, best)
    }
}

/// The search tree: for every position reached so far, how often it was visited and what the simulations
/// through it scored in total.
struct PuctSearch<'a> {
    puzzle: &'a Puzzle,
    exploration: f64,
    prng: &'a mut Prng,
    t: &'a Tracer,
    visits: Vec<i64>,
    total: Vec<f64>,
    expanded: Vec<bool>,
    changed: Vec<bool>, // visited since its note was last written
    tree: TracedNodes,
    view: Vec<Option<Node>>,
}

impl<'a> PuctSearch<'a> {
    fn new(puzzle: &'a Puzzle, exploration: f64, prng: &'a mut Prng, t: &'a Tracer) -> PuctSearch<'a> {
        let n = puzzle.parent.len();
        let mut search = PuctSearch {
            puzzle,
            exploration,
            prng,
            t,
            visits: vec![0; n],
            total: vec![0.0; n],
            expanded: vec![false; n],
            changed: vec![false; n],
            tree: t.nodes("tree", "tree"),
            view: vec![None; n],
        };
        search.view[0] = Some(search.tree.create_labelled(0, "start"));
        search
    }

    fn view(&self, node: usize) -> Option<Node> {
        self.view[node]
    }

    /// The average score of the simulations through a node; 0 for a node not visited yet.
    fn mean(&self, node: usize) -> f64 {
        if self.visits[node] > 0 { self.total[node] / self.visits[node] as f64 } else { 0.0 }
    }

    /// What the search knows about a move plus what it is still owed: the mean so far, and a bonus that is
    /// proportional to the prior and shrinks each time the move is visited.
    fn puct(&self, node: usize) -> f64 {
        let parent = self.puzzle.parent[node] as usize;
        let bonus = self.puzzle.prior[node] * square_root(self.visits[parent] as f64) / (1 + self.visits[node]) as f64;
        self.mean(node) + self.exploration * bonus
    }

    /// Run the simulations and return the first move visited most. The first `shown` are recorded in full;
    /// after that only new nodes are, and the counts are brought up to date every `report_every`.
    fn search(&mut self, simulations: i64, shown: i64, report_every: i64) -> usize {
        for simulation in 1..=simulations {
            let reported = simulation <= shown || simulation % report_every == 0 || simulation == simulations;
            if reported {
                self.t.set("simulation", simulation);
            }
            if simulation > shown {
                self.t.pause();
            }
            let path = self.select();
            let leaf = *path.last().unwrap();
            self.t.resume(); // a node must never be added unseen
            if !self.puzzle.moves[leaf].is_empty() && !self.expanded[leaf] {
                self.expand(leaf);
            }
            if simulation > shown {
                self.t.pause();
            }
            let value = self.playout(leaf);
            self.t.resume();
            self.back_up(&path, value);
            if simulation <= shown {
                for &node in &path {
                    if node != 0 {
                        self.tree.mark(self.view[node].unwrap(), "idle");
                    }
                }
            }
            if reported {
                self.write_notes();
            }
            if simulation == shown && simulation < simulations {
                self.t.note(format!(
                    "Later simulations repeat these steps. From here on only new nodes are shown as they appear, \
                     and the counts are brought up to date every {report_every} simulations"
                ));
            }
        }
        let moves = &self.puzzle.moves[0];
        let mut chosen = moves[0];
        for &mv in moves {
            if self.visits[mv] > self.visits[chosen] {
                chosen = mv;
            }
        }
        chosen
    }

    /// Walk down from the start by the highest PUCT score until a position not expanded yet, or a finished
    /// line. Returns the positions passed through.
    fn select(&mut self) -> Vec<usize> {
        let puzzle = self.puzzle;
        let mut node = 0;
        let mut path = vec![0];
        while self.expanded[node] && !puzzle.moves[node].is_empty() {
            let moves = &puzzle.moves[node];
            let mut best = moves[0];
            let mut best_score = 0.0;
            for &mv in moves {
                let score = self.puct(mv);
                self.t.set(format!("PUCT of {}", puzzle.name[mv]), ((score * 100.0 + 0.5) as i64) as f64 / 100.0);
                if mv == moves[0] || score > best_score {
                    best = mv;
                    best_score = score;
                }
            }
            for &mv in moves {
                self.t.set(format!("PUCT of {}", puzzle.name[mv]), Json::Null);
            }
            node = best;
            self.tree.mark(self.view[node].unwrap(), "active");
            path.push(node);
        }
        path
    }

    /// Add a child for every move from the position, each labelled with its prior.
    fn expand(&mut self, node: usize) {
        let puzzle = self.puzzle;
        for (k, &mv) in puzzle.moves[node].iter().enumerate() {
            let label = format!("{} {}%", puzzle.name[mv], (puzzle.prior[mv] * 100.0 + 0.5) as i64);
            let child = self.tree.create_labelled(0, &label);
            self.view[mv] = Some(child);
            self.tree.set_child(self.view[node].unwrap(), &k.to_string(), child);
        }
        self.expanded[node] = true;
    }

    /// Finish the line from a position with random moves and return its score.
    fn playout(&mut self, mut node: usize) -> f64 {
        let puzzle = self.puzzle;
        if puzzle.moves[node].is_empty() {
            self.t.note(format!(
                "{} is a finished line: it scores {}",
                puzzle.name[node],
                two_places(puzzle.score[node])
            ));
            return puzzle.score[node];
        }
        let mut story = format!("A random playout from {}:", puzzle.name[node]);
        while !puzzle.moves[node].is_empty() {
            let moves = &puzzle.moves[node];
            node = moves[self.prng.next_int(moves.len())];
            story += &format!(" {}", puzzle.name[node]);
        }
        self.t.note(format!("{}, which scores {}", story, two_places(puzzle.score[node])));
        puzzle.score[node]
    }

    /// Count the simulation, and add its score, in every position on the way down.
    fn back_up(&mut self, path: &[usize], value: f64) {
        for &node in path {
            self.visits[node] += 1;
            self.total[node] += value;
            self.changed[node] = true;
        }
    }

    /// Write visits and mean score beside every node that has been visited since the last time.
    /// A finished line scores the same every time, so only its visits are written.
    fn write_notes(&mut self) {
        for node in 0..self.visits.len() {
            if self.changed[node] {
                self.changed[node] = false;
                let view = self.view[node].unwrap();
                if !self.puzzle.moves[node].is_empty() {
                    self.tree.note(view, format!("{}x {}", self.visits[node], two_places(self.mean(node))));
                } else {
                    self.tree.note(view, format!("{}x", self.visits[node]));
                }
            }
        }
    }
}

pub fn run(input: &Json, t: &Tracer) {
    t.legend("active", "The path of this simulation");
    t.legend("path", "Chosen move");
    t.legend("target", "Best line");
    let puzzle = Puzzle::new(&input["nodes"]);
    let mut prng = Prng::new(input["seed"].as_u64());
    let mut search = PuctSearch::new(&puzzle, input["exploration"].as_f64(), &mut prng, t);
    let simulations = input["simulations"].as_i64();
    let chosen = search.search(simulations, input["shown"].as_i64(), input["report_every"].as_i64());
    search.tree.mark(search.view(chosen).unwrap(), "path");
    let (best_score, line) = puzzle.best_line(0);
    let mut names = String::new();
    for &node in &line {
        if let Some(view) = search.view(node)
            && node != chosen
        {
            search.tree.mark(view, "target");
        }
        if !names.is_empty() {
            names += " ";
        }
        names += &puzzle.name[node];
    }
    let verdict =
        if line[0] == chosen { "The search found its first move" } else { "The search chose a different first move" };
    t.note(format!(
        "The search chooses {}, visited {} times in {} simulations. Trying every line shows the best is {}, which \
         scores {}. {}",
        puzzle.name[chosen],
        search.visits[chosen],
        simulations,
        names,
        two_places(best_score),
        verdict
    ));
}
