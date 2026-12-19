//! D* Lite: plan backwards from the goal, then, when a wall appears, repair only the costs that it changed.

use algoviz::prelude::*;

const INFINITY_COST: i64 = 1000000; // the cost of a cell with no route to the goal; shown as an empty cell
const SCALE: i64 = 100; // a key [k1, k2] goes into the queue as the one number k1 * SCALE + k2 (every k2 here is below 100)

/// a + b, where anything plus infinity is infinity.
fn plus(a: i64, b: i64) -> i64 {
    if a >= INFINITY_COST || b >= INFINITY_COST { INFINITY_COST } else { a + b }
}

/// The planner. g is a cell's cost to the goal as last worked out; rhs is what its neighbours say it should be.
///
/// A cell whose two numbers differ is inconsistent and waits in the queue. Search runs from the goal towards the
/// robot, so a cost is the length of the best route from the cell to the goal.
struct DStarLite<'a> {
    grid: &'a mut TracedGrid,     // shows g; the search and the robot are drawn here
    rhs_grid: &'a mut TracedGrid, // shows rhs
    t: &'a Tracer,
    start: usize, // where the robot is
    goal: usize,
    blocked: Vec<bool>, // walls that appeared after the map was drawn
    g: Vec<i64>,
    rhs: Vec<i64>,
    queued: Vec<bool>,
    queued_key: Vec<i64>,
    open: TracedPriorityQueue<usize>,
    km: i64, // how far the robot has moved since the first search: keeps old keys comparable
    expanded: i64,
    expanded_state: &'static str, // the colour of a cell expanded by this search
    shown: Vec<&'static str>,     // each cell's search colour, under the robot's plan
    walked: Vec<bool>,
}

impl<'a> DStarLite<'a> {
    fn new(
        grid: &'a mut TracedGrid,
        rhs_grid: &'a mut TracedGrid,
        t: &'a Tracer,
        start: usize,
        goal: usize,
        blocked: Vec<bool>,
    ) -> DStarLite<'a> {
        let size = grid.size();
        let mut planner = DStarLite {
            grid,
            rhs_grid,
            t,
            start,
            goal,
            blocked,
            g: vec![INFINITY_COST; size],
            rhs: vec![INFINITY_COST; size],
            queued: vec![false; size],
            queued_key: vec![0; size],
            open: t.priority_queue_of("open", "g"),
            km: 0,
            expanded: 0,
            expanded_state: "visited",
            shown: vec!["idle"; size],
            walked: vec![false; size],
        };
        planner.set_rhs(goal, 0);
        planner.update_vertex(goal);
        planner
    }

    // -- costs ------------------------------------------------------------------------------------

    /// The Manhattan distance: never more than the true number of steps.
    fn h(&self, a: usize, b: usize) -> i64 {
        (self.grid.row(a) as i64 - self.grid.row(b) as i64).abs()
            + (self.grid.col(a) as i64 - self.grid.col(b) as i64).abs()
    }

    /// The cost of a step between neighbouring cells: 1, or infinity into or out of a new wall.
    fn cost(&self, a: usize, b: usize) -> i64 {
        if self.blocked[a] || self.blocked[b] { INFINITY_COST } else { 1 }
    }

    /// The queue key [min(g, rhs) + h(robot, s) + km, min(g, rhs)], packed into one number.
    fn key(&self, s: usize) -> i64 {
        let m = self.g[s].min(self.rhs[s]);
        (m + self.h(self.start, s) + self.km) * SCALE + m
    }

    /// rhs as its definition says: the cheapest step to a neighbour plus that neighbour's g.
    fn best_rhs(&self, s: usize) -> i64 {
        match self.next_step(s) {
            None => INFINITY_COST,
            Some(n) => plus(self.cost(s, n), self.g[n]),
        }
    }

    // -- what is shown ----------------------------------------------------------------------------

    fn set_g(&mut self, s: usize, value: i64) {
        self.g[s] = value;
        if value == INFINITY_COST {
            self.grid.clear(self.grid.row(s), self.grid.col(s));
        } else {
            self.grid.set_cell(s, value);
        }
    }

    fn set_rhs(&mut self, s: usize, value: i64) {
        self.rhs[s] = value;
        if value == INFINITY_COST {
            self.rhs_grid.clear(self.rhs_grid.row(s), self.rhs_grid.col(s));
        } else {
            self.rhs_grid.set_cell(s, value);
        }
    }

    /// Colour a cell by what the search did to it, unless the robot, the goal or a new wall is there.
    fn paint(&mut self, s: usize, state: &'static str) {
        self.shown[s] = state;
        if s != self.start && s != self.goal && !self.walked[s] && !self.blocked[s] {
            self.grid.mark_cell(s, state);
        }
    }

    // -- the algorithm ----------------------------------------------------------------------------

    /// Put u in the queue if it is inconsistent, with its current key; forget it if it is not.
    fn update_vertex(&mut self, u: usize) {
        if self.g[u] != self.rhs[u] {
            let k = self.key(u);
            if !self.queued[u] || self.queued_key[u] != k {
                self.queued[u] = true;
                self.queued_key[u] = k;
                self.open.push(u, k);
                self.paint(u, "frontier");
            }
        } else if self.queued[u] {
            self.queued[u] = false; // its entry stays in the queue, out of date, and is dropped when it comes up
        }
    }

    /// Expand inconsistent cells in key order until the robot's cell is consistent and no key is smaller.
    fn compute_shortest_path(&mut self) {
        self.expanded = 0;
        while !self.open.is_empty()
            && (self.open.min_priority() < self.key(self.start) as f64 || self.rhs[self.start] > self.g[self.start])
        {
            let k_old = self.open.min_priority();
            let u = self.open.pop();
            if !self.queued[u] || self.queued_key[u] as f64 != k_old {
                continue; // an out-of-date entry
            }
            let k_new = self.key(u);
            if k_old < k_new as f64 {
                self.queued_key[u] = k_new; // the robot has moved since u was queued: queue it again, later
                self.open.push(u, k_new);
            } else if self.g[u] > self.rhs[u] {
                // Overconsistent: a cheaper route was found. Settle it and tell the neighbours.
                self.queued[u] = false;
                self.set_g(u, self.rhs[u]);
                self.expanded += 1;
                self.paint(u, self.expanded_state);
                for s in self.grid.neighbors(u) {
                    let candidate = plus(self.cost(s, u), self.g[u]);
                    if s != self.goal && candidate < self.rhs[s] {
                        self.set_rhs(s, candidate);
                    }
                    self.update_vertex(s);
                }
            } else {
                // Underconsistent: the route u relied on got dearer. Forget g, and recheck whoever relied on u.
                let g_old = self.g[u];
                self.set_g(u, INFINITY_COST);
                self.expanded += 1;
                self.paint(u, self.expanded_state);
                for s in self.grid.neighbors(u) {
                    if s != self.goal && self.rhs[s] == plus(self.cost(s, u), g_old) {
                        self.set_rhs(s, self.best_rhs(s));
                    }
                    self.update_vertex(s);
                }
                self.update_vertex(u);
            }
        }
        self.t.set("expanded", self.expanded);
    }

    /// A wall appears at b: every step into or out of b now costs infinity. Fix the rhs of the cells this touches.
    fn add_wall(&mut self, b: usize) {
        let g_b = self.g[b];
        self.blocked[b] = true;
        self.grid.mark_cell(b, "rejected");
        self.rhs_grid.mark_cell(b, "rejected");
        for s in self.grid.neighbors(b) {
            let before = if self.blocked[s] { INFINITY_COST } else { 1 }; // what the step from s into b cost until now
            if s != self.goal && self.rhs[s] == plus(before, g_b) {
                self.set_rhs(s, self.best_rhs(s)); // s's best step was into b
            }
            self.update_vertex(s);
        }
        if self.rhs[b] != INFINITY_COST {
            self.set_rhs(b, INFINITY_COST); // no step out of b is possible any more
        }
        self.update_vertex(b);
    }

    /// The neighbour with the cheapest step plus cost to the goal, or None if every one is infinite. Untraced.
    fn next_step(&self, s: usize) -> Option<usize> {
        let (r, c) = (self.grid.row(s) as i64, self.grid.col(s) as i64);
        let mut best = None;
        let mut best_cost = INFINITY_COST;
        let around = [(r - 1, c), (r, c + 1), (r + 1, c), (r, c - 1)];
        for (nr, nc) in around {
            if nr >= 0
                && nr < self.grid.rows() as i64
                && nc >= 0
                && nc < self.grid.cols() as i64
                && !self.grid.is_wall(nr, nc)
            {
                let n = self.grid.cell(nr, nc);
                let through = plus(self.cost(s, n), self.g[n]);
                if through < best_cost {
                    best = Some(n);
                    best_cost = through;
                }
            }
        }
        best
    }

    /// The cells from the robot to the goal, always taking the next step.
    fn plan(&self) -> Vec<usize> {
        let mut cells = vec![self.start];
        while *cells.last().unwrap() != self.goal {
            cells.push(self.next_step(*cells.last().unwrap()).unwrap());
        }
        cells
    }

    /// Draw the robot's plan, or with no state put back the search colours under it.
    fn show_plan(&self, cells: &[usize], state: Option<&str>) {
        for &s in cells {
            if s != self.start && s != self.goal && !self.walked[s] {
                self.grid.mark_cell(s, state.unwrap_or(self.shown[s]));
            }
        }
    }
}

/// How many cells a new search on the changed map would expand. Run without recording.
fn from_scratch(
    grid: &mut TracedGrid,
    rhs_grid: &mut TracedGrid,
    t: &Tracer,
    start: usize,
    goal: usize,
    blocked: &[bool],
) -> i64 {
    t.pause();
    let mut planner = DStarLite::new(grid, rhs_grid, t, start, goal, blocked.to_vec());
    planner.compute_shortest_path();
    t.resume();
    planner.expanded
}

/// Move a robot from start to goal, replanning when new walls appear. Returns the cells it walked through.
///
/// `changes` lists, for a number of moves, the cells that become walls once the robot has made that many.
fn d_star_lite(
    grid: &mut TracedGrid,
    rhs_grid: &mut TracedGrid,
    t: &Tracer,
    start: usize,
    goal: usize,
    changes: &[(i64, Vec<usize>)],
) -> Vec<usize> {
    let size = grid.size();
    let mut planner = DStarLite::new(grid, rhs_grid, t, start, goal, vec![false; size]);
    planner.grid.mark_cell(goal, "target");
    planner.rhs_grid.mark_cell(goal, "target");
    planner.grid.mark_cell(start, "pivot");
    planner.compute_shortest_path();
    let mut planned = if planner.rhs[start] != INFINITY_COST { planner.plan() } else { Vec::new() };
    planner.show_plan(&planned, Some("path"));
    let mut walked = vec![start];
    let mut last = start;
    let mut moves = 0;
    while planner.start != goal {
        if planner.rhs[planner.start] == INFINITY_COST {
            t.note("rhs of the robot's cell is infinite: no route to the goal is left");
            break;
        }
        let step = planner.next_step(planner.start).unwrap();
        planner.walked[planner.start] = true;
        planner.grid.mark_cell(planner.start, "done");
        planner.start = step;
        planner.grid.mark_cell(step, "pivot");
        walked.push(step);
        moves += 1;
        t.set("moves", moves);
        let mut new_walls = Vec::new();
        for (after, cells) in changes {
            if *after == moves {
                new_walls.extend_from_slice(cells);
            }
        }
        if new_walls.is_empty() || step == goal {
            continue;
        }
        t.note("The robot sees new walls: every step into one now costs infinity. Repair the plan instead of starting again");
        planner.show_plan(&planned, None);
        planner.km += planner.h(last, planner.start);
        last = planner.start;
        t.set("km", planner.km);
        for &b in &new_walls {
            if b != planner.start
                && b != goal
                && !planner.blocked[b]
                && !planner.grid.is_wall(planner.grid.row(b), planner.grid.col(b))
            {
                planner.add_wall(b);
            }
        }
        planner.expanded_state = "tree";
        planner.compute_shortest_path();
        let fresh = from_scratch(planner.grid, planner.rhs_grid, t, planner.start, goal, &planner.blocked);
        t.note(format!(
            "Cells expanded to repair the plan: {}. A new search from scratch would expand {}",
            planner.expanded, fresh
        ));
        planned = if planner.rhs[planner.start] != INFINITY_COST { planner.plan() } else { Vec::new() };
        planner.show_plan(&planned, Some("path"));
    }
    walked
}

pub fn run(input: &Json, t: &Tracer) {
    t.legend("pivot", "Robot");
    t.legend("done", "Walked");
    t.legend("rejected", "New wall");
    t.legend("visited", "Expanded");
    t.legend("tree", "Repaired");
    let mut grid = t.grid("g", &input["grid"]);
    let mut rhs_grid = t.grid("rhs", &input["grid"]);
    let mut changes = Vec::new();
    for change in input["changes"].as_array() {
        let mut cells = Vec::new();
        for wall in change["walls"].as_array() {
            cells.push(grid.cell(wall[0].as_i64(), wall[1].as_i64()));
        }
        changes.push((change["after"].as_i64(), cells));
    }
    let start = grid.cell(input["start"][0].as_i64(), input["start"][1].as_i64());
    let goal = grid.cell(input["goal"][0].as_i64(), input["goal"][1].as_i64());
    d_star_lite(&mut grid, &mut rhs_grid, t, start, goal, &changes);
}
