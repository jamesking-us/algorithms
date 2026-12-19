//! Flood fill: paint every cell that can be reached from a start cell, by recursion.

use algoviz::prelude::*;

/// Paint this cell, then every unpainted cell that can be reached through it.
fn fill(grid: &mut TracedGrid, t: &Tracer, cell: usize, depth: i64, painted: &mut [bool], order: &mut Vec<usize>) {
    t.enter("fill", &[("r", grid.row(cell).into()), ("c", grid.col(cell).into())]);
    painted[cell] = true;
    order.push(cell);
    grid.set_cell(cell, depth); // how many calls are open, this one included
    grid.mark_cell(cell, "active");
    for neighbor in grid.neighbors(cell) {
        if !painted[neighbor] {
            fill(grid, t, neighbor, depth + 1, painted, order);
        }
    }
    grid.mark_cell(cell, "done");
    t.exit();
}

/// Return the cells reachable from start, in the order they were painted.
fn flood_fill(grid: &mut TracedGrid, t: &Tracer, start: usize) -> Vec<usize> {
    let mut painted = vec![false; grid.size()];
    let mut order = Vec::new();
    fill(grid, t, start, 1, &mut painted, &mut order);
    t.set("painted", order.len());
    order
}

pub fn run(input: &Json, t: &Tracer) {
    let mut grid = t.grid("grid", &input["grid"]);
    let start = grid.cell(input["start"][0].as_i64(), input["start"][1].as_i64());
    flood_fill(&mut grid, t, start);
}
