//! Theta*: A* on a grid whose paths may run at any angle, because a cell may take its parent's parent as its own when it can see it.

use algoviz::prelude::*;

/// The four straight steps, then the diagonals.
const STEPS: [(i64, i64); 8] = [(-1, 0), (0, 1), (1, 0), (0, -1), (-1, 1), (1, 1), (1, -1), (-1, -1)];

/// The square root by Newton's iteration.
///
/// Lengths along a line at any angle need real square roots. Newton's iteration is written out, with a fixed number
/// of steps, so that all four languages of this site compute exactly the same numbers. In your own code, call the
/// library's sqrt.
fn square_root(value: f64) -> f64 {
    if value <= 0.0 {
        return 0.0;
    }
    let mut root = (value + 1.0) / 2.0; // never below the true root
    for _ in 0..40 {
        root = (root + value / root) / 2.0;
    }
    root
}

/// The straight-line distance between the centres of two cells.
fn distance(grid: &TracedGrid, a: usize, b: usize) -> f64 {
    let dr = grid.row(a) as i64 - grid.row(b) as i64;
    let dc = grid.col(a) as i64 - grid.col(b) as i64;
    square_root((dr * dr + dc * dc) as f64)
}

fn is_open(grid: &TracedGrid, r: i64, c: i64) -> bool {
    r >= 0 && r < grid.rows() as i64 && c >= 0 && c < grid.cols() as i64 && !grid.is_wall(r, c)
}

/// A step to one of the eight neighbours. A diagonal step may not cut a corner: both cells beside it must be open.
fn can_step(grid: &TracedGrid, r: i64, c: i64, dr: i64, dc: i64) -> bool {
    is_open(grid, r + dr, c + dc) && is_open(grid, r + dr, c) && is_open(grid, r, c + dc)
}

/// The cells that the straight segment from the centre of a to the centre of b passes through, after a.
///
/// Only whole numbers are used. `error` says which grid line the segment crosses next: a line between columns if it
/// is positive, a line between rows if it is negative, and a corner of four cells if it is zero. At a corner the
/// segment also touches the two cells beside it; with `corners` they are included.
fn line_cells(grid: &TracedGrid, a: usize, b: usize, corners: bool) -> Vec<usize> {
    let (mut r, mut c) = (grid.row(a) as i64, grid.col(a) as i64);
    let (r_end, c_end) = (grid.row(b) as i64, grid.col(b) as i64);
    let (rows, cols) = ((r_end - r).abs(), (c_end - c).abs());
    let step_r = if r_end > r { 1 } else { -1 };
    let step_c = if c_end > c { 1 } else { -1 };
    let mut error = cols - rows;
    let mut cells = Vec::new();
    while r != r_end || c != c_end {
        if error > 0 {
            c += step_c;
            error -= 2 * rows;
        } else if error < 0 {
            r += step_r;
            error += 2 * cols;
        } else {
            if corners {
                cells.push(grid.cell(r, c + step_c));
                cells.push(grid.cell(r + step_r, c));
            }
            r += step_r;
            c += step_c;
            error += 2 * cols - 2 * rows;
        }
        cells.push(grid.cell(r, c));
    }
    cells
}

/// Whether the segment between the centres of a and b touches no wall.
fn line_of_sight(grid: &TracedGrid, a: usize, b: usize) -> bool {
    for cell in line_cells(grid, a, b, true) {
        if grid.is_wall(grid.row(cell), grid.col(cell)) {
            return false;
        }
    }
    true
}

/// Return the turning points of a short any-angle path from start to goal, or an empty list if there is none.
fn theta_star(grid: &mut TracedGrid, t: &Tracer, start: usize, goal: usize) -> Vec<usize> {
    let mut cost = vec![0.0; grid.size()];
    let mut parent: Vec<Option<usize>> = vec![None; grid.size()];
    let mut done = vec![false; grid.size()];
    let mut open_set = t.priority_queue_of("open", "grid");
    let mut explained = false;
    let mut expanded = 0;

    grid.mark_cell(goal, "target");
    parent[start] = Some(start);
    grid.set_real(grid.row(start), grid.col(start), 0.0);
    grid.mark_cell(start, "frontier");
    open_set.push(start, distance(grid, start, goal));

    while !open_set.is_empty() {
        let u = open_set.pop();
        if done[u] {
            continue; // a stale entry: u was expanded earlier at a lower cost
        }
        done[u] = true;
        expanded += 1;
        t.set("expanded", expanded);
        grid.mark_cell(u, "active");
        if u == goal {
            break;
        }
        let (r, c) = (grid.row(u) as i64, grid.col(u) as i64);
        for (dr, dc) in STEPS {
            if !can_step(grid, r, c, dr, dc) {
                continue;
            }
            let v = grid.cell(r + dr, c + dc);
            if done[v] {
                continue;
            }
            let p = parent[u].unwrap();
            let via;
            let candidate;
            if line_of_sight(grid, p, v) {
                via = p; // straight from u's parent, skipping u
                candidate = cost[p] + distance(grid, p, v);
            } else {
                via = u; // one step from u, as in A*
                candidate = cost[u] + distance(grid, u, v);
            }
            if parent[v].is_none() || candidate < cost[v] {
                cost[v] = candidate;
                parent[v] = Some(via);
                grid.set_real(r + dr, c + dc, candidate);
                grid.mark_cell(v, "frontier");
                open_set.push(v, candidate + distance(grid, v, goal));
                if via != u && !explained {
                    explained = true;
                    t.note(format!(
                        "({}, {}) can see ({}, {}), the parent of ({}, {}): its cost is measured along the straight line from there",
                        r + dr,
                        c + dc,
                        grid.row(via),
                        grid.col(via),
                        r,
                        c
                    ));
                }
            }
        }
        grid.mark_cell(u, "visited");
    }

    if !done[goal] {
        t.note("The open set is empty: there is no route to the goal");
        return Vec::new();
    }
    let mut points = vec![goal];
    while *points.last().unwrap() != start {
        points.push(parent[*points.last().unwrap()].unwrap());
    }
    points.reverse();
    for k in 1..points.len() {
        for cell in line_cells(grid, points[k - 1], points[k], false) {
            grid.mark_cell(cell, "path");
        }
    }
    for &point in &points {
        grid.mark_cell(point, "pivot");
    }
    t.set("Theta* length", cost[goal]);
    points
}

/// What plain A* found: its path, its length and how many cells it expanded.
struct AStarResult {
    path: Vec<usize>,
    length: f64,
    expanded: i64,
}

/// Plain A* with the same eight steps and the same estimate.
fn a_star(grid: &TracedGrid, t: &Tracer, start: usize, goal: usize) -> AStarResult {
    let mut cost = vec![0.0; grid.size()];
    let mut parent: Vec<Option<usize>> = vec![None; grid.size()];
    let mut done = vec![false; grid.size()];
    let mut queue = t.priority_queue("a-star queue");
    parent[start] = Some(start);
    queue.push(start, distance(grid, start, goal));
    let mut expanded = 0;
    while !queue.is_empty() {
        let u = queue.pop();
        if done[u] {
            continue;
        }
        done[u] = true;
        expanded += 1;
        if u == goal {
            break;
        }
        let (r, c) = (grid.row(u) as i64, grid.col(u) as i64);
        for (dr, dc) in STEPS {
            if can_step(grid, r, c, dr, dc) {
                let v = grid.cell(r + dr, c + dc);
                let candidate = cost[u] + distance(grid, u, v);
                if parent[v].is_none() || candidate < cost[v] {
                    cost[v] = candidate;
                    parent[v] = Some(u);
                    queue.push(v, candidate + distance(grid, v, goal));
                }
            }
        }
    }
    if !done[goal] {
        return AStarResult { path: Vec::new(), length: 0.0, expanded };
    }
    let mut path = vec![goal];
    while *path.last().unwrap() != start {
        path.push(parent[*path.last().unwrap()].unwrap());
    }
    path.reverse();
    AStarResult { path, length: cost[goal], expanded }
}

/// Run A* without recording it, and draw its path on a second copy of the map.
fn compare(grid: &TracedGrid, a_star_grid: &TracedGrid, t: &Tracer, start: usize, goal: usize) {
    t.pause();
    let found = a_star(grid, t, start, goal);
    t.resume();
    a_star_grid.mark_cell(goal, "target");
    for &cell in &found.path {
        a_star_grid.mark_cell(cell, "path");
    }
    t.set("A* length", found.length);
    t.note(format!(
        "A* with the same eight steps can only turn at 45 or 90 degrees. It expanded {} cells",
        found.expanded
    ));
}

pub fn run(input: &Json, t: &Tracer) {
    t.legend("pivot", "Turning point");
    let mut grid = t.grid("map", &input["grid"]);
    let start = grid.cell(input["start"][0].as_i64(), input["start"][1].as_i64());
    let goal = grid.cell(input["goal"][0].as_i64(), input["goal"][1].as_i64());
    if !theta_star(&mut grid, t, start, goal).is_empty() {
        let a_star_grid = t.grid("a-star", &input["grid"]);
        compare(&grid, &a_star_grid, t, start, goal);
    }
}
