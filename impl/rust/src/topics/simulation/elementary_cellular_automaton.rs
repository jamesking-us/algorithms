//! Elementary cellular automata: a row of cells, each next state looked up from its three-cell neighbourhood.
//!
//! A neighbourhood of three cells, each 0 or 1, is one of eight patterns, 111 down to 000. The rule
//! number, written in binary, lists the new state for each pattern: bit k is the new state for the
//! pattern whose value is k. Every generation is one row, and the rows fill the grid downwards.

use algoviz::prelude::*;

const PATTERNS: [&str; 8] = ["111", "110", "101", "100", "011", "010", "001", "000"];

/// The rule written out as a table: under each pattern, the state it produces.
fn rule_table(t: &Tracer, rule: i64) -> TracedGrid {
    let mut table = t.table("rule", &[format!("rule {rule}")], &PATTERNS);
    for k in 0..8 {
        table.set(0, k, (rule >> (7 - k)) & 1);
    }
    table
}

/// A live cell holds 1 and is coloured; a dead cell is left empty.
fn show_live(world: &mut TracedGrid, r: usize, c: usize) {
    world.set(r, c, 1);
    world.mark(r, c, "done");
}

/// The state of cell c of the previous row, which is row r - 1 of the grid. Off the ends: 0, or wrap around.
fn cell_above(world: &TracedGrid, row: &[i64], r: usize, c: i64, wrap: bool) -> i64 {
    let cols = row.len() as i64;
    let mut c = c;
    if wrap {
        c = (c + cols) % cols;
    } else if c < 0 || c >= cols {
        return 0;
    }
    world.get(r - 1, c);
    row[c as usize]
}

/// Compute row r of the grid from row r - 1, which is `row`.
fn next_row(world: &mut TracedGrid, table: &TracedGrid, row: &[i64], r: usize, wrap: bool) -> Vec<i64> {
    let mut next = vec![0; row.len()];
    for c in 0..row.len() {
        let left = cell_above(world, row, r, c as i64 - 1, wrap);
        let centre = cell_above(world, row, r, c as i64, wrap);
        let right = cell_above(world, row, r, c as i64 + 1, wrap);
        let pattern = 4 * left + 2 * centre + right;
        next[c] = table.get(0, 7 - pattern);
        if next[c] == 1 {
            show_live(world, r, c);
        }
    }
    next
}

/// Fill the grid row by row. Rows after the first `detailed_rows` are computed without showing each lookup.
fn automaton(
    world: &mut TracedGrid,
    table: &TracedGrid,
    t: &Tracer,
    first: Vec<i64>,
    wrap: bool,
    detailed_rows: usize,
) -> Vec<Vec<i64>> {
    let cols = first.len();
    let mut rows = vec![first];
    for c in 0..cols {
        if rows[0][c] == 1 {
            show_live(world, 0, c);
        }
    }
    for r in 1..world.rows() {
        let detailed = r <= detailed_rows;
        if r == detailed_rows + 1 {
            t.note("Skipping ahead: each further row is worked out the same way, and only its result is shown.");
        }
        if !detailed {
            t.pause();
        }
        let next = next_row(world, table, &rows[rows.len() - 1], r, wrap);
        rows.push(next);
        if !detailed {
            t.resume();
            for c in 0..cols {
                if rows[r][c] == 1 {
                    show_live(world, r, c);
                }
            }
        }
        t.set("generation", r);
    }
    rows
}

/// The live cells drawn as O in the input's first row or, given a seed, each cell live with the given chance.
fn first_row(input: &Json, cols: usize) -> Vec<i64> {
    let mut first = vec![0; cols];
    if input.contains("seed") {
        let mut prng = Prng::new(input["seed"].as_u64());
        let percent = input["percent"].as_i64();
        for cell in first.iter_mut() {
            *cell = if prng.next_int(100i64) < percent { 1 } else { 0 };
        }
        return first;
    }
    let line = input["world"]["cells"][0].as_str().as_bytes();
    for (c, cell) in first.iter_mut().enumerate() {
        *cell = if line[c] == b'O' { 1 } else { 0 };
    }
    first
}

pub fn run(input: &Json, t: &Tracer) {
    let mut world = t.grid("world", &input["world"]);
    let table = rule_table(t, input["rule"].as_i64());
    let first = first_row(input, world.cols());
    automaton(&mut world, &table, t, first, input["wrap"].as_bool(), input["detailed_rows"].as_usize());
}
