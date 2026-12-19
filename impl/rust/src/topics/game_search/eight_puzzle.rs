//! The eight puzzle by A*: slide tiles into order, always expanding the board that looks cheapest to finish from.

use std::collections::{HashMap, HashSet};

use algoviz::prelude::*;

type Tiles = [i64; 9];

const GOAL: Tiles = [1, 2, 3, 4, 5, 6, 7, 8, 0]; // 0 is the blank
const ROW_STEP: [i64; 4] = [-1, 0, 1, 0]; // the blank moves up, right, down, left
const COL_STEP: [i64; 4] = [0, 1, 0, -1];

/// A board as one number, its tiles read row by row: 123456780 is the goal.
fn encode(tiles: &Tiles) -> i64 {
    let mut code = 0;
    for &tile in tiles {
        code = code * 10 + tile;
    }
    code
}

fn decode(mut code: i64) -> Tiles {
    let mut tiles = [0; 9];
    for i in (0..9).rev() {
        tiles[i] = code % 10;
        code /= 10;
    }
    tiles
}

fn blank_of(tiles: &Tiles) -> usize {
    tiles.iter().position(|&tile| tile == 0).unwrap()
}

/// A slide never changes whether the number of tile pairs out of order is even, and the goal has none.
fn solvable(tiles: &Tiles) -> bool {
    let mut inversions = 0;
    for i in 0..9 {
        for j in i + 1..9 {
            if tiles[i] != 0 && tiles[j] != 0 && tiles[i] > tiles[j] {
                inversions += 1;
            }
        }
    }
    inversions % 2 == 0
}

/// How far every tile is from its place, in moves, ignoring that tiles block each other.
fn manhattan(tiles: &Tiles) -> i64 {
    let mut total = 0;
    for (i, &tile) in tiles.iter().enumerate() {
        if tile != 0 {
            let i = i as i64;
            let home = tile - 1;
            total += (i / 3 - home / 3).abs() + (i % 3 - home % 3).abs();
        }
    }
    total
}

/// How many tiles are not in their place: each needs at least one move.
fn misplaced(tiles: &Tiles) -> i64 {
    let mut count = 0;
    for i in 0..9 {
        if tiles[i] != 0 && tiles[i] != GOAL[i] {
            count += 1;
        }
    }
    count
}

struct EightPuzzle<'a> {
    board: &'a mut TracedGrid,
    heuristic: String,
    t: &'a Tracer,
    shown: Tiles, // the tiles the board on screen holds
}

impl<'a> EightPuzzle<'a> {
    fn new(board: &'a mut TracedGrid, heuristic: String, t: &'a Tracer) -> EightPuzzle<'a> {
        let mut shown = [0; 9];
        for (i, tile) in shown.iter_mut().enumerate() {
            *tile = board.value(i / 3, i % 3);
        }
        EightPuzzle { board, heuristic, t, shown }
    }

    fn estimate(&self, tiles: &Tiles) -> i64 {
        if self.heuristic == "manhattan" { manhattan(tiles) } else { misplaced(tiles) }
    }

    /// Put a board on screen, changing only the cells that differ.
    fn show(&mut self, tiles: &Tiles) {
        for i in 0..9 {
            if tiles[i] != self.shown[i] {
                if tiles[i] == 0 {
                    self.board.clear(i / 3, i % 3);
                } else {
                    self.board.set(i / 3, i % 3, tiles[i]);
                }
                self.shown[i] = tiles[i];
            }
        }
    }

    /// A*: expand boards in order of moves made so far plus estimated moves still to make.
    /// Both heuristics never overestimate, so the first time the goal is expanded its path is
    /// as short as possible. Returns the boards from start to goal, as numbers.
    fn search(&mut self, start: &Tiles) -> Vec<i64> {
        let mut open = self.t.priority_queue::<i64>("open");
        let mut moves: HashMap<i64, i64> = HashMap::from([(encode(start), 0)]); // the fewest moves known to reach each board
        let mut parent: HashMap<i64, i64> = HashMap::from([(encode(start), -1)]);
        let mut closed: HashSet<i64> = HashSet::new();
        open.push(encode(start), self.estimate(start));
        let mut expanded = 0;
        let goal = encode(&GOAL);
        while !open.is_empty() {
            let code = open.pop();
            if closed.contains(&code) {
                continue; // an older entry for a board already expanded by a shorter way
            }
            closed.insert(code);
            let tiles = decode(code);
            self.show(&tiles);
            expanded += 1;
            self.t.set("moves made", moves[&code]);
            self.t.set("estimate left", self.estimate(&tiles));
            self.t.set("expanded", expanded);
            if code == goal {
                break;
            }
            let blank = blank_of(&tiles) as i64;
            for k in 0..4 {
                let r = blank / 3 + ROW_STEP[k];
                let c = blank % 3 + COL_STEP[k];
                if !(0..=2).contains(&r) || !(0..=2).contains(&c) {
                    continue;
                }
                let mut child = tiles;
                child[blank as usize] = child[(r * 3 + c) as usize];
                child[(r * 3 + c) as usize] = 0;
                let child_code = encode(&child);
                if closed.contains(&child_code) {
                    continue;
                }
                let known = moves.get(&child_code).copied();
                if known.is_none_or(|m| moves[&code] + 1 < m) {
                    let made = moves[&code] + 1;
                    moves.insert(child_code, made);
                    parent.insert(child_code, code);
                    open.push(child_code, made + self.estimate(&child));
                }
            }
        }
        let mut path = vec![goal];
        while parent[path.last().unwrap()] != -1 {
            path.push(parent[path.last().unwrap()]);
        }
        path.reverse();
        self.t.note(format!(
            "Solved in {} moves after expanding {} boards. Now the moves from the start",
            path.len() - 1,
            expanded
        ));
        path
    }

    /// Show the solution one slide at a time, marking each tile that moves.
    fn replay(&mut self, path: &[i64]) {
        self.show(&decode(path[0]));
        self.t.set("estimate left", Json::Null);
        self.t.set("expanded", Json::Null);
        let mut landed: Option<usize> = None;
        for k in 1..path.len() {
            if let Some(cell) = landed {
                self.board.mark(cell / 3, cell % 3, "idle");
            }
            let cell = blank_of(&decode(path[k - 1])); // the tile slides into where the blank was
            landed = Some(cell);
            self.t.set("moves made", k);
            self.show(&decode(path[k]));
            self.board.mark(cell / 3, cell % 3, "path");
        }
    }
}

/// Count, on screen, the pairs of tiles out of order when the board is read row by row,
/// marking the tiles that are part of such a pair. Returns the count.
fn show_disorder(board: &TracedGrid, tiles: &Tiles, t: &Tracer) -> i64 {
    let mut pairs = 0;
    t.set("pairs out of order", pairs);
    let mut involved = [false; 9];
    for i in 0..9 {
        if tiles[i] == 0 {
            continue;
        }
        board.mark(i / 3, i % 3, "active");
        for j in i + 1..9 {
            let other = tiles[j];
            if other != 0 && tiles[i] > other {
                pairs += 1;
                t.set("pairs out of order", pairs);
                involved[i] = true;
                involved[j] = true;
                board.mark(j / 3, j % 3, "rejected");
            }
        }
        board.mark(i / 3, i % 3, if involved[i] { "rejected" } else { "visited" });
    }
    pairs
}

pub fn run(input: &Json, t: &Tracer) {
    let mut tiles = [0; 9];
    let mut values = Vec::new();
    let mut i = 0;
    for row in input["board"].as_array() {
        let mut cells = Vec::new();
        for tile in row.as_array() {
            tiles[i] = tile.as_i64();
            cells.push(if tiles[i] != 0 { Json::from(tiles[i]) } else { Json::Null });
            i += 1;
        }
        values.push(Json::Array(cells));
    }
    let mut board = t.grid("board", &Json::object(vec![("values", Json::Array(values))]));
    if !solvable(&tiles) {
        let pairs = show_disorder(&board, &tiles, t);
        let counted = if pairs == 1 { "1 pair of tiles is".to_string() } else { format!("{pairs} pairs of tiles are") };
        t.note(format!(
            "{counted} out of order, an odd number. Every slide keeps that number odd or even, and the goal has none: \
             no solution"
        ));
        return;
    }
    let mut puzzle = EightPuzzle::new(&mut board, input["heuristic"].as_str().to_string(), t);
    let path = puzzle.search(&tiles);
    puzzle.replay(&path);
}
