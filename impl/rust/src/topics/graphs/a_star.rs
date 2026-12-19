//! A* search on a grid: Dijkstra's algorithm steered by an estimate of the distance to go.

use algoviz::prelude::*;

/// The number of steps from a to b if there were no walls: never an overestimate.
fn manhattan(grid: &TracedGrid, a: usize, b: usize) -> usize {
    grid.row(a).abs_diff(grid.row(b)) + grid.col(a).abs_diff(grid.col(b))
}

/// Return the cells of a shortest path from start to goal, or an empty list if there is none.
fn a_star(grid: &mut TracedGrid, t: &Tracer, start: usize, goal: usize) -> Vec<usize> {
    let unreached = grid.size();
    let mut cost = vec![unreached; grid.size()];
    let mut parent: Vec<Option<usize>> = vec![None; grid.size()];
    let mut done = vec![false; grid.size()];
    let mut open_set = t.priority_queue_of("open", "grid");

    grid.mark_cell(goal, "target");
    cost[start] = 0;
    grid.set_cell(start, 0);
    grid.mark_cell(start, "frontier");
    open_set.push(start, manhattan(grid, start, goal));

    while !open_set.is_empty() {
        let u = open_set.pop();
        if done[u] {
            continue; // a stale entry: u was expanded earlier at a lower cost
        }
        done[u] = true;
        grid.mark_cell(u, "active");
        if u == goal {
            break;
        }
        for v in grid.neighbors(u) {
            let candidate = cost[u] + 1;
            if candidate < cost[v] {
                cost[v] = candidate;
                parent[v] = Some(u);
                grid.set_cell(v, candidate);
                grid.mark_cell(v, "frontier");
                open_set.push(v, candidate + manhattan(grid, v, goal));
            }
        }
        grid.mark_cell(u, "visited");
    }

    let mut path = Vec::new();
    if done[goal] {
        let mut cell = Some(goal);
        while let Some(c) = cell {
            path.push(c);
            grid.mark_cell(c, "path");
            cell = parent[c];
        }
        path.reverse();
    } else {
        t.note("The open set is empty: there is no route to the goal");
    }
    path
}

pub fn run(input: &Json, t: &Tracer) {
    let mut grid = t.grid("grid", &input["grid"]);
    let start = grid.cell(input["start"][0].as_usize(), input["start"][1].as_usize());
    let goal = grid.cell(input["goal"][0].as_usize(), input["goal"][1].as_usize());
    a_star(&mut grid, t, start, goal);
}
