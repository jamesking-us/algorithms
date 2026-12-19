//! Knight's tour: visit every square once with a knight, always moving to the square with the fewest onward moves.
//!
//! That rule, Warnsdorff's, almost never meets a dead end. When it does, the search backs up and tries
//! the next square in the same order.

use algoviz::prelude::*;

/// The eight knight moves, clockwise from two up and one right. Ties between squares are broken in this order.
const MOVES: [(i64, i64); 8] = [(-2, 1), (-1, 2), (1, 2), (2, 1), (2, -1), (1, -2), (-1, -2), (-2, -1)];

/// A square the knight could jump to, with the number of onward moves it has.
struct Candidate {
    degree: i64,
    r: i64,
    c: i64,
}

/// Searches for a tour of an n-by-n board, numbering the squares in the order the knight visits them.
struct KnightsTour<'a> {
    board: &'a mut TracedGrid,
    t: &'a Tracer,
    n: i64,
    visited: Vec<bool>,
    backtracks: i64,
}

impl<'a> KnightsTour<'a> {
    fn new(board: &'a mut TracedGrid, t: &'a Tracer) -> KnightsTour<'a> {
        let n = board.rows() as i64;
        KnightsTour { board, t, n, visited: vec![false; (n * n) as usize], backtracks: 0 }
    }

    /// The knight makes its move-th jump to (r, c). Complete the tour from there, or return false.
    fn visit(&mut self, r: i64, c: i64, mv: i64) -> bool {
        let at = self.index(r, c);
        self.visited[at] = true;
        self.board.set(r, c, mv);
        if mv == self.n * self.n {
            self.board.mark(r, c, "path"); // the last square: every square has its number
            return true;
        }
        self.board.mark(r, c, "active");

        // Warnsdorff's rule: look at every free square in reach and count its onward moves.
        let mut candidates = Vec::new(); // in the order of MOVES
        for (dr, dc) in MOVES {
            if self.free(r + dr, c + dc) {
                let degree = self.onward(r + dr, c + dc);
                self.board.set(r + dr, c + dc, degree); // shown on the empty square until the choice is made
                candidates.push(Candidate { degree, r: r + dr, c: c + dc });
            }
        }
        // Fewest onward moves first; the sort is stable, so ties keep the order of MOVES.
        candidates.sort_by_key(|x| x.degree);
        for next in &candidates {
            self.board.clear(next.r, next.c);
        }
        if candidates.is_empty() {
            self.board.mark(r, c, "rejected"); // a dead end before the board is full
        }

        for next in &candidates {
            self.board.mark(r, c, "visited");
            if self.visit(next.r, next.c, mv + 1) {
                return true;
            }
            self.backtracks += 1; // back here: try the next square in the same order
            self.t.set("backtracks", self.backtracks);
            self.board.mark(r, c, "active");
        }

        // Every square in reach led to a dead end: take this jump back.
        self.visited[at] = false;
        self.board.clear(r, c);
        self.board.mark(r, c, "idle");
        false
    }

    fn index(&self, r: i64, c: i64) -> usize {
        (r * self.n + c) as usize
    }

    /// Is (r, c) on the board and not visited yet?
    fn free(&self, r: i64, c: i64) -> bool {
        r >= 0 && r < self.n && c >= 0 && c < self.n && !self.visited[self.index(r, c)]
    }

    /// How many free squares a knight standing on (r, c) could jump to.
    fn onward(&self, r: i64, c: i64) -> i64 {
        let mut count = 0;
        for (dr, dc) in MOVES {
            if self.free(r + dr, c + dc) {
                count += 1;
            }
        }
        count
    }
}

/// Look for a tour of the board starting at (row, col). The board's cells end up holding the move numbers.
fn knights_tour(board: &mut TracedGrid, t: &Tracer, row: i64, col: i64) -> bool {
    let mut tour = KnightsTour::new(board, t);
    let found = tour.visit(row, col, 1);
    if found {
        board.mark(row, col, "path");
    } else {
        t.note("Every order has been tried: there is no tour from this square");
    }
    found
}

pub fn run(input: &Json, t: &Tracer) {
    let n = input["n"].as_usize();
    let mut rows = Vec::new();
    let mut cols = Vec::new();
    for k in 0..n {
        rows.push((n - k).to_string());
        cols.push(((b'a' + k as u8) as char).to_string());
    }
    let mut board = t.table("board", &rows, &cols);
    t.legend("active", "Knight");
    t.legend("visited", "Visited");
    t.legend("rejected", "Dead end");
    t.legend("path", "First and last square");
    knights_tour(&mut board, t, input["start"][0].as_i64(), input["start"][1].as_i64());
}
