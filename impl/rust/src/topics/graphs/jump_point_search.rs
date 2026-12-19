//! Jump point search: A* on a uniform grid that skips over the cells where every best path looks the same.

use algoviz::prelude::*;

const STRAIGHT: i64 = 10; // the cost of one step: 14 is close to 10·√2
const DIAGONAL: i64 = 14;

/// The four straight steps, then the diagonals.
const COMPASS: [(i64, i64); 8] = [(-1, 0), (0, 1), (1, 0), (0, -1), (-1, 1), (1, 1), (1, -1), (-1, -1)];

fn sign(x: i64) -> i64 {
    x.signum()
}

fn compass_name(dr: i64, dc: i64) -> String {
    let rows = ["north", "", "south"];
    let cols = ["west", "", "east"];
    let vertical = rows[(dr + 1) as usize];
    let horizontal = cols[(dc + 1) as usize];
    let dash = if !vertical.is_empty() && !horizontal.is_empty() { "-" } else { "" };
    format!("{vertical}{dash}{horizontal}")
}

/// The cost from a to b if there were no walls: diagonal steps while both coordinates differ, straight ones after.
fn octile(grid: &TracedGrid, a: usize, b: usize) -> i64 {
    let rows = grid.row(a).abs_diff(grid.row(b)) as i64;
    let cols = grid.col(a).abs_diff(grid.col(b)) as i64;
    STRAIGHT * rows.max(cols) + (DIAGONAL - STRAIGHT) * rows.min(cols)
}

fn is_open(grid: &TracedGrid, r: i64, c: i64) -> bool {
    0 <= r && r < grid.rows() as i64 && 0 <= c && c < grid.cols() as i64 && !grid.is_wall(r, c)
}

/// Whether a step from (r, c) in direction (dr, dc) is allowed. A diagonal step may not cut a corner:
/// both cells it passes between must be open.
fn can_step(grid: &TracedGrid, r: i64, c: i64, dr: i64, dc: i64) -> bool {
    is_open(grid, r + dr, c + dc) && is_open(grid, r + dr, c) && is_open(grid, r, c + dc)
}

/// After a straight step (dr, dc) into (r, c): must the cell beside it, on the given side (1 or -1), be
/// reached through here? It must if it is open and the cell behind it is a wall: then nothing could step
/// to it diagonally from the cell we came from.
fn forced(grid: &TracedGrid, r: i64, c: i64, dr: i64, dc: i64, side: i64) -> bool {
    let beside_r = r + side * dc;
    let beside_c = c + side * dr;
    is_open(grid, beside_r, beside_c) && !is_open(grid, beside_r - dr, beside_c - dc)
}

/// One search on one grid, with the cells it has shown so far.
struct JumpPointSearch<'a> {
    grid: &'a mut TracedGrid,
    t: &'a Tracer,
    goal: usize,
    shown: Vec<bool>,     // cells that already have a colour: scanned, queued or the goal
    scanned: i64,         // how many cells the scans have passed over
    expanded: i64,        // how many cells have been taken off the queue and expanded
    explained: [bool; 2], // whether a straight and a diagonal jump point have been explained yet
}

impl<'a> JumpPointSearch<'a> {
    fn new(grid: &'a mut TracedGrid, t: &'a Tracer, goal: usize) -> JumpPointSearch<'a> {
        let mut shown = vec![false; grid.size()];
        shown[goal] = true;
        JumpPointSearch { grid, t, goal, shown, scanned: 0, expanded: 0, explained: [false, false] }
    }

    /// Return the cells of a cheapest path from start to the goal, or an empty list if there is none.
    fn search(&mut self, start: usize) -> Vec<usize> {
        let size = self.grid.size();
        let mut cost = vec![-1i64; size];
        let mut parent: Vec<Option<usize>> = vec![None; size];
        let mut done = vec![false; size];
        let mut open_set = self.t.priority_queue_of("open", "grid");

        self.grid.mark_cell(self.goal, "target");
        cost[start] = 0;
        self.shown[start] = true;
        self.grid.set_cell(start, 0);
        self.grid.mark_cell(start, "frontier");
        open_set.push(start, octile(self.grid, start, self.goal));

        while !open_set.is_empty() {
            let u = open_set.pop();
            if done[u] {
                continue; // a stale entry: u was expanded earlier at a lower cost
            }
            done[u] = true;
            self.expanded += 1;
            self.t.set("expanded", self.expanded);
            self.grid.mark_cell(u, "active");
            if u == self.goal {
                break;
            }
            for (dr, dc) in self.directions(u, parent[u]) {
                self.t.set("scan", compass_name(dr, dc));
                let (r, c) = (self.grid.row(u) as i64, self.grid.col(u) as i64);
                let Some(v) = self.jump(r, c, dr, dc) else { continue };
                if done[v] {
                    continue;
                }
                self.explain(v, dr, dc);
                let candidate = cost[u] + octile(self.grid, u, v);
                if cost[v] == -1 || candidate < cost[v] {
                    cost[v] = candidate;
                    parent[v] = Some(u);
                    self.shown[v] = true;
                    self.grid.set_cell(v, candidate);
                    self.grid.mark_cell(v, "frontier");
                    open_set.push(v, candidate + octile(self.grid, v, self.goal));
                }
            }
            self.grid.mark_cell(u, "done");
        }

        if !done[self.goal] {
            self.t.note("The open set is empty: there is no route to the goal");
            return Vec::new();
        }
        self.t.set("path cost", cost[self.goal]);
        self.mark_path(&parent)
    }

    /// Scan from (r, c) in direction (dr, dc) and return the first jump point, or None if the scan ends at a wall.
    /// A jump point is the goal, a cell with a forced neighbour, or a cell on a diagonal from which a straight
    /// scan finds one of those.
    fn jump(&mut self, mut r: i64, mut c: i64, dr: i64, dc: i64) -> Option<usize> {
        while can_step(self.grid, r, c, dr, dc) {
            r += dr;
            c += dc;
            let cell = self.grid.cell(r, c);
            if cell == self.goal {
                return Some(cell);
            }
            if dr == 0 || dc == 0 {
                if forced(self.grid, r, c, dr, dc, 1) || forced(self.grid, r, c, dr, dc, -1) {
                    return Some(cell);
                }
            } else if self.jump(r, c, dr, 0).is_some() || self.jump(r, c, 0, dc).is_some() {
                return Some(cell);
            }
            self.pass_over(cell);
        }
        None
    }

    /// Show that a scan went through a cell without stopping: it never enters the queue from this direction.
    fn pass_over(&mut self, cell: usize) {
        if !self.shown[cell] {
            self.shown[cell] = true;
            self.scanned += 1;
            self.grid.mark_cell(cell, "visited");
        }
    }

    /// The directions worth scanning from a cell, given the jump point it was reached from. Every other
    /// direction leads to cells that are reached at least as cheaply without passing through this cell.
    fn directions(&self, cell: usize, parent: Option<usize>) -> Vec<(i64, i64)> {
        let Some(parent) = parent else {
            return COMPASS.to_vec();
        };
        let r = self.grid.row(cell) as i64;
        let c = self.grid.col(cell) as i64;
        let dr = sign(r - self.grid.row(parent) as i64);
        let dc = sign(c - self.grid.col(parent) as i64);
        if dr != 0 && dc != 0 {
            return vec![(dr, 0), (0, dc), (dr, dc)];
        }
        let mut result = vec![(dr, dc)];
        for side in [1, -1] {
            if forced(self.grid, r, c, dr, dc, side) {
                result.push((side * dc, side * dr));
                result.push((dr + side * dc, dc + side * dr));
            }
        }
        result
    }

    /// Say why a scan stopped at v, the first time a straight scan stops and the first time a diagonal one does.
    fn explain(&mut self, v: usize, dr: i64, dc: i64) {
        let kind = if dr == 0 || dc == 0 { 0 } else { 1 };
        if v == self.goal || self.explained[kind] {
            return;
        }
        self.explained[kind] = true;
        let place = format!("({}, {})", self.grid.row(v), self.grid.col(v));
        if kind == 0 {
            self.t.note(format!(
                "The scan stops at {place}: a wall hides the cell beside it from the cells behind, so a best path to that cell may have to turn here"
            ));
        } else {
            self.t.note(format!(
                "The diagonal scan stops at {place}: a straight scan from it reaches the goal or a cell where a path may turn, so a best path may leave the diagonal here"
            ));
        }
    }

    /// Walk back from the goal through the jump points, filling in the cells between them.
    fn mark_path(&mut self, parent: &[Option<usize>]) -> Vec<usize> {
        let mut path = vec![self.goal];
        let mut cell = self.goal;
        while let Some(previous) = parent[cell] {
            let mut r = self.grid.row(cell) as i64;
            let mut c = self.grid.col(cell) as i64;
            let dr = sign(self.grid.row(previous) as i64 - r);
            let dc = sign(self.grid.col(previous) as i64 - c);
            while cell != previous {
                r += dr;
                c += dc;
                cell = self.grid.cell(r, c);
                path.push(cell);
            }
        }
        path.reverse();
        for &step in &path {
            self.grid.mark_cell(step, "path");
        }
        path
    }
}

/// How many cells plain A* takes off its queue on the same map, with the same costs and the same estimate.
/// It uses one of the tracer's queues so that ties are broken the same way in every language.
fn a_star_expansions(grid: &TracedGrid, t: &Tracer, start: usize, goal: usize) -> i64 {
    let mut cost = vec![-1i64; grid.size()];
    let mut done = vec![false; grid.size()];
    let mut queue = t.priority_queue::<usize>("a-star");
    cost[start] = 0;
    queue.push(start, octile(grid, start, goal));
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
        let r = grid.row(u) as i64;
        let c = grid.col(u) as i64;
        for (dr, dc) in COMPASS {
            if can_step(grid, r, c, dr, dc) {
                let v = grid.cell(r + dr, c + dc);
                let candidate = cost[u] + if dr == 0 || dc == 0 { STRAIGHT } else { DIAGONAL };
                if cost[v] == -1 || candidate < cost[v] {
                    cost[v] = candidate;
                    queue.push(v, candidate + octile(grid, v, goal));
                }
            }
        }
    }
    expanded
}

/// Return the cells of a cheapest path from start to goal, or an empty list if there is none.
/// Steps go to any of the eight neighbours; a diagonal step may not cut a corner.
fn jump_point_search(grid: &mut TracedGrid, t: &Tracer, start: usize, goal: usize) -> Vec<usize> {
    let mut search = JumpPointSearch::new(grid, t, goal);
    let path = search.search(start);
    let (expanded, scanned) = (search.expanded, search.scanned);
    t.pause(); // the comparison is not part of the search: run it without recording
    let plain = a_star_expansions(grid, t, start, goal);
    t.resume();
    t.note(format!(
        "Jump point search took {expanded} cells off its queue and scanned {scanned}. A* on the same map takes {plain} cells off its queue"
    ));
    path
}

pub fn run(input: &Json, t: &Tracer) {
    let mut grid = t.grid("grid", &input["grid"]);
    let start = grid.cell(input["start"][0].as_usize(), input["start"][1].as_usize());
    let goal = grid.cell(input["goal"][0].as_usize(), input["goal"][1].as_usize());
    jump_point_search(&mut grid, t, start, goal);
}
