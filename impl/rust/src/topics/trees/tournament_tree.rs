//! A tournament tree (winner tree): merge k sorted runs by playing matches up a binary tree, and after each output replay only the matches on one path.

use algoviz::prelude::*;

const NOBODY: i64 = -1; // a node whose runs are all used up

fn run_name(r: i64) -> String {
    format!("run {}", (b'A' + r as u8) as char)
}

/// A winner tree over k sorted runs, stored as a binary heap is.
///
/// Leaf r holds the head of run r: the smallest value of the run not yet output. Every inner
/// node holds the winner of the match between its two children, the smaller value, so the root
/// holds the smallest head of all. The number of leaves is k rounded up to a power of two;
/// the extra leaves hold runs that are empty from the start.
struct TournamentTree {
    t: Tracer,
    k: i64,
    leaves: i64,
    runs: Vec<TracedArray>,
    cursor: Vec<i64>, // the position of each run's head
    tree: TracedArray,
    who: Vec<i64>, // which run each node's value came from
    output: TracedArray,
    marked: Vec<i64>, // tree nodes the last replay marked
}

impl TournamentTree {
    fn new(t: &Tracer, runs: &[Vec<i64>]) -> TournamentTree {
        let k = runs.len() as i64;
        let leaves = leaves_for(k);
        let mut traced = Vec::new();
        for (r, run) in runs.iter().enumerate() {
            traced.push(t.array(&run_name(r as i64), run.clone()));
        }
        let cursor = vec![0; k as usize];
        let tree = t.array_with_layout("tree", vec![0; (2 * leaves - 1) as usize], "heap");
        tree.range("heap", 0, 2 * leaves - 2);
        let who = vec![NOBODY; (2 * leaves - 1) as usize];
        let total: usize = runs.iter().map(|run| run.len()).sum();
        let output = t.array("output", vec![0; total]);
        output.extent(0, total);
        TournamentTree { t: t.clone(), k, leaves, runs: traced, cursor, tree, who, output, marked: Vec::new() }
    }

    /// Put each run's head in its leaf, then play every match from the bottom level up.
    fn build(&mut self) {
        self.t.note("Each leaf takes the head of its run");
        for r in 0..self.leaves {
            self.load_leaf(r);
        }
        self.t.note("Play every match, from the last inner node back to the root: the smaller value wins");
        let mut node = self.leaves - 2;
        while node >= 0 {
            self.play(node);
            node -= 1;
        }
    }

    /// Output the root's value, take the next value from its run, and replay the matches on that leaf's path.
    fn merge(&mut self) -> Vec<i64> {
        let mut merged = Vec::new();
        while self.who[0] != NOBODY {
            let winner = self.who[0];
            let value = self.tree.get(0);
            self.output.set(merged.len(), value);
            merged.push(value);
            let w = winner as usize;
            self.runs[w].mark(self.cursor[w], "done");
            self.cursor[w] += 1;
            self.clear_marks();
            self.t.set("winner", run_name(winner));
            let leaf = self.leaves - 1 + winner;
            self.load_leaf(winner);
            let mut node = leaf;
            while node > 0 {
                // only the matches on the path from this leaf can change
                node = (node - 1) / 2;
                self.mark(node);
                self.play(node);
            }
        }
        self.clear_marks();
        self.t.note("Every run is used up: the merge is complete");
        merged
    }

    /// Leaf r takes the head of run r, or is out of the game if the run is used up.
    fn load_leaf(&mut self, r: i64) {
        let leaf = self.leaves - 1 + r;
        if r < self.k && self.cursor[r as usize] < self.runs[r as usize].size() as i64 {
            let run = &self.runs[r as usize];
            let at = self.cursor[r as usize];
            run.pointer("head", at);
            let head = run.get(at);
            self.tree.set(leaf, head);
            self.who[leaf as usize] = r;
        } else {
            if r < self.k {
                self.runs[r as usize].pointer("head", -1);
            }
            self.who[leaf as usize] = NOBODY;
            self.tree.set(leaf, 0);
            self.tree.mark(leaf, "rejected");
        }
    }

    /// The match at an inner node: the smaller of its children's values goes up; on a tie the left one.
    fn play(&mut self, node: i64) {
        let left = 2 * node + 1;
        let right = 2 * node + 2;
        if self.who(left) == NOBODY && self.who(right) == NOBODY {
            self.who[node as usize] = NOBODY;
            self.tree.set(node, 0);
            self.tree.mark(node, "rejected");
            return;
        }
        let winner = if self.who(right) == NOBODY {
            left // a walkover: the right side has no runs left
        } else if self.who(left) == NOBODY || self.tree.less(right, left) {
            right
        } else {
            left
        };
        self.who[node as usize] = self.who(winner);
        let value = self.tree.get(winner);
        self.tree.set(node, value);
    }

    fn who(&self, node: i64) -> i64 {
        self.who[node as usize]
    }

    fn mark(&mut self, node: i64) {
        self.tree.mark(node, "active");
        self.marked.push(node);
    }

    /// Unmark the path the last replay walked, except nodes that are out of the game.
    fn clear_marks(&mut self) {
        for &node in &self.marked {
            if self.who(node) != NOBODY {
                self.tree.mark(node, "idle");
            }
        }
        self.marked.clear();
    }
}

fn leaves_for(k: i64) -> i64 {
    let mut leaves = 1;
    while leaves < k {
        leaves *= 2;
    }
    leaves
}

pub fn run(input: &Json, t: &Tracer) {
    let runs: Vec<Vec<i64>> = input["runs"].as_array().iter().map(|run| run.as_i64_vec()).collect();
    let mut tree = TournamentTree::new(t, &runs);
    tree.build();
    tree.merge();
}
