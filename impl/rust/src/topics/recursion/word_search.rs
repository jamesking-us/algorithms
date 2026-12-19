//! Word search: find a word in a grid of letters along a path of neighbouring cells, using no cell twice.
//!
//! Depth-first search with backtracking: mark a cell while it is on the path, unmark it on the way back.

use algoviz::prelude::*;

/// Up, right, down, left: the order every grid in this project uses.
const STEPS: [(i64, i64); 4] = [(-1, 0), (0, 1), (1, 0), (0, -1)];

struct WordSearch<'a> {
    rows: &'a [TracedText], // rows[r] is row r of the grid, one letter per cell
    word: &'a TracedText,
    t: &'a Tracer,
    on_path: Vec<Vec<bool>>,
    path: Vec<(usize, usize)>,
}

impl<'a> WordSearch<'a> {
    fn new(rows: &'a [TracedText], word: &'a TracedText, t: &'a Tracer) -> Self {
        let on_path = vec![vec![false; rows[0].size()]; rows.len()];
        WordSearch {
            rows,
            word,
            t,
            on_path,
            path: Vec::new(),
        }
    }

    /// Try every cell as the start. Return the cells of the first path that spells the word, or nothing.
    fn find(&mut self) -> Vec<(usize, usize)> {
        for r in 0..self.rows.len() {
            for c in 0..self.rows[r].size() {
                if self.search(r, c, 0) {
                    return self.path.clone();
                }
            }
        }
        Vec::new()
    }

    /// Can the path go on from cell (r, c) and spell the word from letter i on?
    fn search(&mut self, r: usize, c: usize, i: usize) -> bool {
        if !self.rows[r].equal(c, self.word, i) {
            return false;
        }
        self.t
            .enter("search", &[("row", r.into()), ("col", c.into()), ("i", i.into())]);
        self.on_path[r][c] = true; // mark: this cell is in use
        self.path.push((r, c));
        self.rows[r].mark(c, "path");
        self.word.mark(i, "path");
        if i + 1 == self.word.size() {
            self.t.exit();
            return true;
        }
        for (dr, dc) in STEPS {
            let nr = r as i64 + dr;
            let nc = c as i64 + dc;
            if nr >= 0
                && nr < self.rows.len() as i64
                && nc >= 0
                && nc < self.rows[nr as usize].size() as i64
                && !self.on_path[nr as usize][nc as usize]
                && self.search(nr as usize, nc as usize, i + 1)
            {
                self.t.exit();
                return true;
            }
        }
        self.on_path[r][c] = false; // unmark: a different path may use this cell
        self.path.pop();
        self.rows[r].mark(c, "idle");
        self.word.mark(i, "idle");
        self.t.exit();
        false
    }
}

pub fn run(input: &Json, t: &Tracer) {
    t.legend("path", "On the path");
    let grid = &input["grid"];
    let mut rows = Vec::new();
    for r in 0..grid.len() {
        rows.push(t.text(&format!("row {r}"), grid[r].as_str()));
    }
    for r in 1..rows.len() {
        rows[r].align(&rows[0], 0); // draw the rows one under another, as a grid
    }
    let word = t.text("word", input["word"].as_str());
    if WordSearch::new(&rows, &word, t).find().is_empty() {
        t.note(format!(
            "No path of neighbouring cells spells {}",
            input["word"].as_str()
        ));
    }
}
