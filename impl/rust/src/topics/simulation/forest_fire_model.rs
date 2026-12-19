//! The forest-fire model of Drossel and Schwabl: trees grow, lightning strikes, and fire spreads from tree to tree.
//!
//! Every cell is empty, a tree or burning, and all cells change at once, each generation computed from the one
//! before: a burning cell burns out and is empty; a tree catches fire if a neighbour above, right, below or left
//! of it is burning, and otherwise is struck by lightning with the small chance f; an empty cell grows a tree with
//! chance p. Fires sweep through whole clusters of trees, so the forest never settles: it grows dense, burns in
//! large fires and grows again.

use algoviz::prelude::*;

const EMPTY: i64 = 0;
const TREE: i64 = 1;
const BURNING: i64 = 2;
const STEPS: [(i64, i64); 4] = [(-1, 0), (0, 1), (1, 0), (0, -1)]; // above, right, below, left

type Cells = Vec<Vec<i64>>;

/// Whether a neighbour of (r, c) above, right, below or left of it is burning.
fn burning_neighbour(cells: &Cells, r: usize, c: usize) -> bool {
    let rows = cells.len() as i64;
    let cols = cells[0].len() as i64;
    for (dr, dc) in STEPS {
        let nr = r as i64 + dr;
        let nc = c as i64 + dc;
        if nr >= 0 && nr < rows && nc >= 0 && nc < cols && cells[nr as usize][nc as usize] == BURNING {
            return true;
        }
    }
    false
}

/// One generation. `cells` is the old forest and is only read; returns the new one. The random draws are made in
/// reading order: one for every tree with no burning neighbour, one for every empty cell.
fn next_generation(forest: &TracedGrid, cells: &Cells, grow: f64, lightning: f64, prng: &mut Prng) -> Cells {
    let rows = cells.len();
    let cols = cells[0].len();
    let mut after = cells.clone();
    for r in 0..rows {
        for c in 0..cols {
            if cells[r][c] == BURNING {
                after[r][c] = EMPTY;
                forest.mark(r, c, "idle");
            } else if cells[r][c] == TREE {
                if burning_neighbour(cells, r, c) {
                    after[r][c] = BURNING;
                    forest.mark(r, c, "path");
                } else if prng.next_double() < lightning {
                    after[r][c] = BURNING;
                    forest.mark(r, c, "frontier");
                }
            } else if prng.next_double() < grow {
                after[r][c] = TREE;
                forest.mark(r, c, "done");
            }
        }
    }
    after
}

fn count(cells: &Cells, state: i64) -> i64 {
    let mut total = 0;
    for row in cells {
        for &cell in row {
            total += if cell == state { 1 } else { 0 };
        }
    }
    total
}

/// Run for `generations` generations, or until nothing burns and nothing can grow or ignite.
#[allow(clippy::too_many_arguments)]
fn forest_fire(
    forest: &TracedGrid,
    chart: &TracedPlot,
    t: &Tracer,
    mut cells: Cells,
    grow: f64,
    lightning: f64,
    generations: i64,
    prng: &mut Prng,
) -> Cells {
    chart.add("trees", 0, count(&cells, TREE));
    chart.add("burning", 0, count(&cells, BURNING));
    for generation in 1..=generations {
        cells = next_generation(forest, &cells, grow, lightning, prng);
        t.set("generation", generation);
        chart.add("trees", generation, count(&cells, TREE));
        chart.add("burning", generation, count(&cells, BURNING));
        if count(&cells, BURNING) == 0 && grow == 0.0 && lightning == 0.0 {
            t.note("Nothing is burning and nothing can grow: the fire is out.");
            break;
        }
    }
    cells
}

/// Trees on `density` percent of the cells, chosen at random, with fires at the cells listed in `fires`.
fn starting_forest(input: &Json, prng: &mut Prng) -> Cells {
    let rows = input["rows"].as_usize();
    let cols = input["cols"].as_usize();
    let density = input["density"].as_i64();
    let mut cells: Cells = vec![vec![EMPTY; cols]; rows];
    for row in cells.iter_mut() {
        for cell in row.iter_mut() {
            *cell = if prng.next_int(100i64) < density { TREE } else { EMPTY };
        }
    }
    if input.contains("fires") {
        for fire in input["fires"].as_array() {
            cells[fire[0].as_usize()][fire[1].as_usize()] = BURNING;
        }
    }
    cells
}

pub fn run(input: &Json, t: &Tracer) {
    t.legend("done", "Tree");
    t.legend("path", "Burning");
    t.legend("frontier", "Struck by lightning");
    let mut prng = Prng::new(input["seed"].as_i64() as u64);
    let cells = starting_forest(input, &mut prng);
    let rows = input["rows"].as_usize();
    let cols = input["cols"].as_usize();
    let mut lines = Vec::new();
    for _ in 0..rows {
        lines.push(Json::from(".".repeat(cols)));
    }
    let forest = t.grid("forest", &Json::object(vec![("cells", Json::Array(lines))]));
    for r in 0..forest.rows() {
        for c in 0..forest.cols() {
            if cells[r][c] == TREE {
                forest.mark(r, c, "done");
            } else if cells[r][c] == BURNING {
                forest.mark(r, c, "path");
            }
        }
    }
    let chart = t.plot("counts", &["trees", "burning"], "generation", "cells");
    let grow = input["grow"].as_f64();
    let lightning = input["lightning"].as_f64();
    t.set("p (grow)", grow);
    t.set("f (lightning)", lightning);
    forest_fire(&forest, &chart, t, cells, grow, lightning, input["generations"].as_i64(), &mut prng);
}
