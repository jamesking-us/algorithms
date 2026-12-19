//! Monte Carlo tree search: choose a move by growing a tree of the moves tried so far, guided by random games.

use algoviz::prelude::*;

const PLAYERS: [&str; 2] = ["A", "B"]; // A moves first

/// A node of the search tree: a pile of stones, and how the games played through it went.
struct Position {
    view: Node,
    stones: i64,
    mover: usize,          // who made the move that led here: 0 for A, 1 for B
    parent: Option<usize>, // its index in the pool
    children: Vec<usize>,  // children[k] is the position after taking k + 1 stones
    visits: i64,           // the games that passed through this position
    wins: i64,             // those of them that `mover` won
}

/// Newton's method for a fixed number of steps: only + - * and /, so every language gets the same digits.
fn square_root(x: f64) -> f64 {
    if x <= 0.0 {
        return 0.0;
    }
    let mut root = if x > 1.0 { x } else { 1.0 };
    for _ in 0..24 {
        root = 0.5 * (root + x / root);
    }
    root
}

/// Search for the best first move in Nim: take 1 to `max_take` stones, whoever takes the last one wins.
struct TreeSearch<'a> {
    max_take: i64,
    exploration: f64,
    prng: &'a mut Prng,
    t: &'a Tracer,
    tree: TracedNodes,
    pool: Vec<Position>, // owns every position; they are referred to by index
    root: usize,
}

impl<'a> TreeSearch<'a> {
    fn new(stones: i64, max_take: i64, exploration: f64, prng: &'a mut Prng, t: &'a Tracer) -> Self {
        let mut search =
            TreeSearch { max_take, exploration, prng, t, tree: t.nodes("tree", "tree"), pool: Vec::new(), root: 0 };
        search.root = search.add(stones, 1, None); // as if B had just moved: A is to move
        search.tree.note(search.pool[search.root].view, "0/0");
        search
    }

    /// Run the four steps `iterations` times. Returns how many stones the most visited first move takes.
    ///
    /// The first `shown` iterations are recorded in full. After that the walk down the tree and
    /// the random game are not recorded, only the new node and the counts that change.
    fn search(&mut self, iterations: i64, shown: i64) -> i64 {
        for iteration in 1..=iterations {
            self.t.set("iteration", iteration);
            if iteration > shown {
                self.t.pause();
            }
            let mut leaf = self.select();
            self.t.resume(); // a node must never be added unseen
            if self.pool[leaf].stones > 0 {
                leaf = self.expand(leaf);
            }
            if iteration > shown {
                self.t.pause();
            }
            let winner = self.playout(leaf);
            self.t.resume();
            self.back_up(leaf, winner);
            if iteration == shown && iteration < iterations {
                self.t.note(
                    "Later iterations repeat these four steps. \
                     From here on only the new node and the counts that change are shown",
                );
            }
        }

        let root = self.root;
        let mut best = self.pool[root].children[0];
        for &child in &self.pool[root].children {
            if self.pool[child].visits > self.pool[best].visits {
                best = child;
            }
        }
        let take = self.pool[root].stones - self.pool[best].stones;
        self.tree.mark(self.pool[root].view, "path");
        self.tree.mark(self.pool[best].view, "path");
        self.t.note(format!(
            "The search chooses to take {}: {} of the {} games started with that move, and A won {} of them",
            take, self.pool[best].visits, iterations, self.pool[best].wins
        ));
        take
    }

    fn add(&mut self, stones: i64, mover: usize, parent: Option<usize>) -> usize {
        let view = self.tree.create(stones);
        self.pool.push(Position { view, stones, mover, parent, children: Vec::new(), visits: 0, wins: 0 });
        self.pool.len() - 1
    }

    /// UCB1: how well the move has done so far, plus a bonus that is large while it has been tried little.
    fn score(&self, child: usize) -> f64 {
        let child = &self.pool[child];
        let parent = &self.pool[child.parent.expect("a child has a parent")];
        let won = child.wins as f64 / child.visits as f64;
        let bonus = square_root(fmath::log(parent.visits as f64) / child.visits as f64);
        won + self.exploration * bonus
    }

    /// Walk down from the root by the best score until a position that still has a move to try, or the end.
    fn select(&mut self) -> usize {
        let mut position = self.root;
        let mut stones = self.tree.value(self.pool[position].view);
        while stones > 0 && self.pool[position].children.len() as i64 == self.max_take.min(stones) {
            let moves = self.pool[position].children.len();
            let mut best = self.pool[position].children[0];
            let mut best_score = 0.0;
            for take in 1..=moves {
                let child = self.pool[position].children[take - 1];
                let child_score = self.score(child);
                self.t.set(format!("score of taking {take}"), child_score);
                if take == 1 || child_score > best_score {
                    best = child;
                    best_score = child_score;
                }
            }
            position = best;
            stones = self.tree.value(self.pool[position].view);
            for take in 1..=moves {
                self.t.set(format!("score of taking {take}"), Json::Null);
            }
        }
        position
    }

    /// Add the position after the first move not tried yet.
    fn expand(&mut self, position: usize) -> usize {
        let take = self.pool[position].children.len() as i64 + 1;
        let child = self.add(self.pool[position].stones - take, 1 - self.pool[position].mover, Some(position));
        self.pool[position].children.push(child);
        let (parent_view, child_view) = (self.pool[position].view, self.pool[child].view);
        self.tree.set_child(parent_view, &take.to_string(), child_view);
        child
    }

    /// Finish the game from a position with random moves. Returns the winner: 0 for A, 1 for B.
    fn playout(&mut self, position: usize) -> usize {
        let mut stones = self.pool[position].stones;
        let mut player = self.pool[position].mover;
        if stones == 0 {
            self.t.note(format!("The game is over here: {} took the last stone and wins", PLAYERS[player]));
            return player;
        }
        let mut story = format!("A random game from here ({stones} left):");
        while stones > 0 {
            player = 1 - player;
            let take = 1 + self.prng.next_int(self.max_take.min(stones));
            stones -= take;
            story += &format!(" {} takes {}", PLAYERS[player], take);
            story += if stones > 0 { "," } else { " and wins" };
        }
        self.t.note(story);
        player
    }

    /// Count the game in every position from the new one back up to the root.
    fn back_up(&mut self, position: usize, winner: usize) {
        let mut position = Some(position);
        while let Some(p) = position {
            let entry = &mut self.pool[p];
            entry.visits += 1;
            if entry.mover == winner {
                entry.wins += 1;
            }
            self.tree.note(entry.view, format!("{}/{}", entry.wins, entry.visits));
            position = entry.parent;
        }
    }
}

pub fn run(input: &Json, t: &Tracer) {
    let mut prng = Prng::new(input["seed"].as_u64());
    let mut search = TreeSearch::new(
        input["stones"].as_i64(),
        input["max_take"].as_i64(),
        input["exploration"].as_f64(),
        &mut prng,
        t,
    );
    search.search(input["iterations"].as_i64(), input["shown"].as_i64());
}
