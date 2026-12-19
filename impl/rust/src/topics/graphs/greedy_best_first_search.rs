//! Greedy best-first search on a grid: always expand the cell that looks closest to the goal.

use algoviz::prelude::*;

/// The number of steps from a to b if there were no walls.
fn manhattan(grid: &TracedGrid, a: usize, b: usize) -> usize {
    grid.row(a).abs_diff(grid.row(b)) + grid.col(a).abs_diff(grid.col(b))
}

/// Return the cells of a path from start to goal, not always a shortest one, or an empty list if there is none.
fn greedy_best_first_search(grid: &mut TracedGrid, t: &Tracer, start: usize, goal: usize) -> Vec<usize> {
    let mut parent: Vec<Option<usize>> = vec![None; grid.size()];
    let mut discovered = vec![false; grid.size()];
    let mut open_set = t.priority_queue_of("open", "grid");

    grid.mark_cell(goal, "target");
    discovered[start] = true;
    let estimate = manhattan(grid, start, goal);
    grid.set_cell(start, estimate);
    grid.mark_cell(start, "frontier");
    open_set.push(start, manhattan(grid, start, goal));

    let mut reached = false;
    while !open_set.is_empty() {
        let u = open_set.pop();
        grid.mark_cell(u, "active");
        if u == goal {
            reached = true;
            break;
        }
        for v in grid.neighbors(u) {
            if !discovered[v] {
                discovered[v] = true;
                parent[v] = Some(u); // the first way in is kept, however long it was
                let estimate = manhattan(grid, v, goal);
                grid.set_cell(v, estimate);
                grid.mark_cell(v, "frontier");
                open_set.push(v, estimate);
            }
        }
        grid.mark_cell(u, "visited");
    }

    let mut path = Vec::new();
    if reached {
        let mut cell = Some(goal);
        while let Some(c) = cell {
            path.push(c);
            grid.mark_cell(c, "path");
            cell = parent[c];
        }
        path.reverse();
        t.set("steps", path.len() - 1);
    } else {
        t.note("The open set is empty: there is no route to the goal");
    }
    path
}

pub fn run(input: &Json, t: &Tracer) {
    let mut grid = t.grid("grid", &input["grid"]);
    let start = grid.cell(input["start"][0].as_usize(), input["start"][1].as_usize());
    let goal = grid.cell(input["goal"][0].as_usize(), input["goal"][1].as_usize());
    greedy_best_first_search(&mut grid, t, start, goal);
}
