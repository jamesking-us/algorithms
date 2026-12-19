//! Sudoku solver: fill the empty cells one at a time, backtracking when a cell has no digit left.

use algoviz::prelude::*;

/// The first empty cell numbered start or above, or the number of cells if there is none.
fn next_empty(grid: &TracedGrid, start: usize) -> usize {
    let mut cell = start;
    while cell < grid.size() && grid.value(grid.row(cell), grid.col(cell)) != 0 {
        cell += 1;
    }
    cell
}

/// Is the digit absent from this cell's row, column and box?
fn allowed(grid: &TracedGrid, r: usize, c: usize, digit: i64) -> bool {
    let n = grid.rows();
    let boxed = if n == 4 { 2 } else { 3 };
    let top = r - r % boxed;
    let left = c - c % boxed;
    for k in 0..n {
        if grid.value(r, k) == digit || grid.value(k, c) == digit {
            return false;
        }
        if grid.value(top + k / boxed, left + k % boxed) == digit {
            return false;
        }
    }
    true
}

/// Fill the empty cells numbered start and above, in reading order.
fn solve(grid: &mut TracedGrid, t: &Tracer, start: usize) -> bool {
    let cell = next_empty(grid, start);
    if cell == grid.size() {
        return true; // no empty cell is left
    }
    let r = grid.row(cell);
    let c = grid.col(cell);
    t.enter("solve", &[("r", r.into()), ("c", c.into())]);
    grid.mark(r, c, "active");
    for digit in 1..=grid.rows() as i64 {
        if allowed(grid, r, c, digit) {
            grid.set(r, c, digit);
            if solve(grid, t, cell + 1) {
                grid.mark(r, c, "done");
                t.exit();
                return true;
            }
            grid.set(r, c, 0); // backtrack: the cells after this one cannot be filled
        }
    }
    grid.mark(r, c, "idle");
    t.exit();
    false
}

/// Fill every empty cell (value 0) of a 4x4 or 9x9 puzzle in place. Return false if it has no solution.
fn solve_sudoku(grid: &mut TracedGrid, t: &Tracer) -> bool {
    for cell in 0..grid.size() {
        if grid.value(grid.row(cell), grid.col(cell)) != 0 {
            grid.mark_cell(cell, "done"); // a given digit: it never changes
        }
    }
    let solved = solve(grid, t, 0);
    if !solved {
        t.note("Every digit has been tried in the first empty cell: the puzzle has no solution");
    }
    solved
}

pub fn run(input: &Json, t: &Tracer) {
    let mut grid = t.grid("grid", &input["grid"]);
    solve_sudoku(&mut grid, t);
}
