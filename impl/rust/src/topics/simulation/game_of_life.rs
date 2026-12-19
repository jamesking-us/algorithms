//! Conway's Game of Life: every cell lives or dies by counting its eight neighbours, all at once.
//!
//! A live cell with two or three live neighbours survives; a dead cell with exactly three comes
//! alive; every other cell is dead in the next generation. Each generation is computed from a copy
//! of the one before, so no cell sees a neighbour that has already changed.

use algoviz::prelude::*;

type Board = Vec<Vec<bool>>;

const OFFSETS: [[i64; 2]; 8] = [[-1, -1], [-1, 0], [-1, 1], [0, -1], [0, 1], [1, -1], [1, 0], [1, 1]];

/// How many of the eight cells around (r, c) are alive. With `wrap` the board is a torus.
fn live_neighbours(alive: &Board, r: usize, c: usize, wrap: bool) -> i64 {
    let rows = alive.len() as i64;
    let cols = alive[0].len() as i64;
    let mut count = 0;
    for offset in &OFFSETS {
        let mut nr = r as i64 + offset[0];
        let mut nc = c as i64 + offset[1];
        if wrap {
            nr = (nr + rows) % rows;
            nc = (nc + cols) % cols;
        } else if nr < 0 || nr >= rows || nc < 0 || nc >= cols {
            continue; // off the edge of a bounded board: always dead
        }
        if alive[nr as usize][nc as usize] {
            count += 1;
        }
    }
    count
}

/// One generation. Returns the new board; `alive` is the old one and is only read.
fn step(board: &TracedGrid, alive: &Board, wrap: bool) -> Board {
    let rows = alive.len();
    let cols = alive[0].len();
    let mut after: Board = vec![vec![false; cols]; rows];
    for r in 0..rows {
        for c in 0..cols {
            let n = live_neighbours(alive, r, c, wrap);
            after[r][c] = n == 3 || (alive[r][c] && n == 2);
            if after[r][c] && !alive[r][c] {
                board.mark(r, c, "frontier"); // will be born
            } else if alive[r][c] && !after[r][c] {
                board.mark(r, c, "rejected"); // will die
            }
        }
    }
    // Only now, with every decision taken, does the board change.
    for r in 0..rows {
        for c in 0..cols {
            if after[r][c] && !alive[r][c] {
                board.mark(r, c, "done");
            } else if alive[r][c] && !after[r][c] {
                board.mark(r, c, "idle");
            }
        }
    }
    after
}

fn population(alive: &Board) -> i64 {
    let mut count = 0;
    for row in alive {
        for &live in row {
            if live {
                count += 1;
            }
        }
    }
    count
}

/// Run until `generations` have passed or the board stops changing. Returns the generation reached.
fn game_of_life(
    board: &TracedGrid,
    chart: &TracedPlot,
    t: &Tracer,
    mut alive: Board,
    wrap: bool,
    generations: i64,
) -> i64 {
    for r in 0..board.rows() {
        for c in 0..board.cols() {
            if alive[r][c] {
                board.mark(r, c, "done");
            }
        }
    }
    let mut generation = 0;
    t.set("generation", generation);
    t.set("population", population(&alive));
    chart.add("population", generation, population(&alive));
    while generation < generations {
        let after = step(board, &alive, wrap);
        generation += 1;
        t.set("generation", generation);
        t.set("population", population(&after));
        chart.add("population", generation, population(&after));
        if after == alive {
            t.note("Nothing changed: the board has settled into a still life.");
            return generation;
        }
        alive = after;
    }
    generation
}

/// The cells drawn as O in the input, or, given a seed, a random soup in which each cell is alive with the given chance.
fn starting_board(input: &Json, rows: usize, cols: usize) -> Board {
    let mut alive: Board = vec![vec![false; cols]; rows];
    if input.contains("seed") {
        let mut prng = Prng::new(input["seed"].as_u64());
        let percent = input["percent"].as_i64();
        for row in alive.iter_mut() {
            for cell in row.iter_mut() {
                *cell = prng.next_int(100i64) < percent;
            }
        }
        return alive;
    }
    for (r, row) in alive.iter_mut().enumerate() {
        let line = input["board"]["cells"][r].as_str().as_bytes();
        for (c, cell) in row.iter_mut().enumerate() {
            *cell = line[c] == b'O';
        }
    }
    alive
}

pub fn run(input: &Json, t: &Tracer) {
    t.legend("done", "Alive");
    t.legend("frontier", "Being born");
    t.legend("rejected", "Dying");
    let board = t.grid("board", &input["board"]);
    let chart = t.plot("population", &["population"], "generation", "cells alive");
    let alive = starting_board(input, board.rows(), board.cols());
    game_of_life(&board, &chart, t, alive, input["wrap"].as_bool(), input["generations"].as_i64());
}
