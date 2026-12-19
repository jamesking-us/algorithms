//! Crowd pathfinding with a flow field, and the funnel algorithm that straightens a path through cells.
//!
//! When many agents head for the same goal, search once, backwards from the goal: a breadth-first search over
//! the grid gives every open cell its distance to the goal, and each cell then points to the neighbour that is
//! one step nearer. That field of arrows is the flow field; every agent, wherever it stands, just follows the
//! arrow under it. Searching from each agent with A* instead costs a search per agent. A path through cells
//! still turns only at right angles; the funnel algorithm pulls it tight, like a string, into the shortest line
//! that stays inside the cells it passes through.

use std::collections::VecDeque;

use algoviz::prelude::*;

type Cell = (i64, i64);
type Point = (f64, f64);
type Table = Vec<Vec<i64>>;

const STEPS: [(i64, i64); 4] = [(-1, 0), (0, 1), (1, 0), (0, -1)]; // up, right, down, left: the order ties are broken in
const ARROWS: [&str; 4] = ["↑", "→", "↓", "←"];
const SHARP: i64 = 3; // field samples along each side of a cell, so that cells show as blocks

fn at(a: &Table, r: i64, c: i64) -> i64 {
    a[r as usize][c as usize]
}

fn at_mut(a: &mut Table, r: i64, c: i64) -> &mut i64 {
    &mut a[r as usize][c as usize]
}

fn cell(cells: &[String], r: i64, c: i64) -> u8 {
    cells[r as usize].as_bytes()[c as usize]
}

/// Breadth-first search from the goal. Returns each cell's number of steps to the goal (-1 if none).
fn distances(cells: &[String], goal: Cell, cost: &mut TracedGrid) -> Table {
    let (rows, cols) = (cells.len() as i64, cells[0].len() as i64);
    let mut dist = vec![vec![-1; cols as usize]; rows as usize];
    *at_mut(&mut dist, goal.0, goal.1) = 0;
    cost.set(goal.0, goal.1, 0);
    let mut queue = VecDeque::from([goal]);
    while let Some((r, c)) = queue.pop_front() {
        for (dr, dc) in STEPS {
            let (nr, nc) = (r + dr, c + dc);
            if 0 <= nr && nr < rows && 0 <= nc && nc < cols && cell(cells, nr, nc) != b'#' && at(&dist, nr, nc) < 0 {
                *at_mut(&mut dist, nr, nc) = at(&dist, r, c) + 1;
                cost.set(nr, nc, at(&dist, nr, nc));
                queue.push_back((nr, nc));
            }
        }
    }
    dist
}

/// Point every reachable cell at its nearest neighbour. Returns the step index for each cell (-1 for none).
fn flow(dist: &Table, cost: &mut TracedGrid) -> Table {
    let (rows, cols) = (dist.len() as i64, dist[0].len() as i64);
    let mut arrow = vec![vec![-1; cols as usize]; rows as usize];
    for r in 0..rows {
        for c in 0..cols {
            if at(dist, r, c) <= 0 {
                continue; // a wall, an unreachable cell or the goal itself
            }
            for (k, (dr, dc)) in STEPS.iter().enumerate() {
                // the first neighbour one step nearer the goal
                let (nr, nc) = (r + dr, c + dc);
                if 0 <= nr && nr < rows && 0 <= nc && nc < cols && at(dist, nr, nc) == at(dist, r, c) - 1 {
                    *at_mut(&mut arrow, r, c) = k as i64;
                    break;
                }
            }
            cost.set_text(r, c, ARROWS[at(&arrow, r, c) as usize]);
        }
    }
    arrow
}

/// Whether open cell a goes before open cell b in A*.
fn better(a: Cell, b: Cell, g: &Table, goal: Cell) -> bool {
    let ha = (a.0 - goal.0).abs() + (a.1 - goal.1).abs();
    let hb = (b.0 - goal.0).abs() + (b.1 - goal.1).abs();
    let (fa, fb) = (at(g, a.0, a.1) + ha, at(g, b.0, b.1) + hb);
    if fa != fb {
        return fa < fb;
    }
    if ha != hb {
        return ha < hb;
    }
    a < b
}

/// A* from start to goal with the Manhattan distance as the estimate. Returns how many cells it expanded.
/// The open cell with the least f = g + h goes next; ties go to the smaller h, then to the earlier cell.
fn a_star(cells: &[String], start: Cell, goal: Cell) -> i64 {
    let (rows, cols) = (cells.len() as i64, cells[0].len() as i64);
    let mut g = vec![vec![-1; cols as usize]; rows as usize];
    let mut closed = vec![vec![0; cols as usize]; rows as usize];
    *at_mut(&mut g, start.0, start.1) = 0;
    let mut frontier = vec![start];
    let mut expanded = 0;
    while !frontier.is_empty() {
        let mut pick = 0;
        for i in 1..frontier.len() {
            if better(frontier[i], frontier[pick], &g, goal) {
                pick = i;
            }
        }
        let (r, c) = frontier.remove(pick);
        if at(&closed, r, c) != 0 {
            continue;
        }
        *at_mut(&mut closed, r, c) = 1;
        expanded += 1;
        if (r, c) == goal {
            break;
        }
        for (dr, dc) in STEPS {
            let (nr, nc) = (r + dr, c + dc);
            if 0 <= nr
                && nr < rows
                && 0 <= nc
                && nc < cols
                && cell(cells, nr, nc) != b'#'
                && at(&closed, nr, nc) == 0
                && (at(&g, nr, nc) < 0 || at(&g, r, c) + 1 < at(&g, nr, nc))
            {
                *at_mut(&mut g, nr, nc) = at(&g, r, c) + 1;
                frontier.push((nr, nc));
            }
        }
    }
    expanded
}

/// Twice the signed area of triangle a, b, c: positive when c is to the left of a -> b.
fn area2(a: Point, b: Point, c: Point) -> f64 {
    (b.0 - a.0) * (c.1 - a.1) - (b.1 - a.1) * (c.0 - a.0)
}

type Gate = (Point, Point);

/// The edge shared by each pair of neighbouring cells on the route, as (left, right) seen walking forward.
/// A cell (r, c) is the unit square centred on (c, rows - 1 - r); the route's ends are portals of one point.
fn portals(route: &[Cell], rows: i64) -> Vec<Gate> {
    let first = (route[0].1 as f64, (rows - 1 - route[0].0) as f64);
    let mut edges = vec![(first, first)];
    for k in 0..route.len() - 1 {
        let (r, c) = route[k];
        let (nr, nc) = route[k + 1];
        let (x, y) = (c as f64, (rows - 1 - r) as f64);
        let (dx, dy) = (nc - c, r - nr); // the step, with y pointing up
        let (mx, my) = (x + dx as f64 * 0.5, y + dy as f64 * 0.5); // the middle of the shared edge
        // The left end is a quarter turn anticlockwise from the step, the right end a quarter turn clockwise.
        edges.push(((mx - dy as f64 * 0.5, my + dx as f64 * 0.5), (mx + dy as f64 * 0.5, my - dx as f64 * 0.5)));
    }
    let end = route[route.len() - 1];
    let last = (end.1 as f64, (rows - 1 - end.0) as f64);
    edges.push((last, last));
    edges
}

/// Add a point to the taut path, unless it adds nothing: a repeat, or a point straight on from the last.
fn turn(corners: &mut Vec<Point>, p: Point, crowd: &TracedPlane) {
    if p == *corners.last().unwrap() {
        return;
    }
    if corners.len() >= 2 && area2(corners[corners.len() - 2], corners[corners.len() - 1], p) == 0.0 {
        *corners.last_mut().unwrap() = p;
        crowd.path("taut path", corners, false, "path");
    } else {
        corners.push(p);
        crowd.extend("taut path", p.0, p.1);
    }
}

/// The simple stupid funnel algorithm: keep a funnel from the apex to the left and right sides of the gates
/// passed so far; narrow it gate by gate; when one side crosses the other, its end is a corner of the path.
fn funnel(gates: &[Gate], crowd: &TracedPlane) -> Vec<Point> {
    let mut apex = gates[0].0;
    let mut left = apex;
    let mut right = apex;
    let (mut left_at, mut right_at) = (0, 0); // the gates the two sides end at
    let mut corners = vec![apex];
    crowd.path("taut path", &corners, false, "path");
    let mut i = 1;
    while i < gates.len() {
        let (new_left, new_right) = gates[i];
        if area2(apex, right, new_right) >= 0.0 {
            // the right side can swing in (or stay)
            if apex == right || area2(apex, left, new_right) < 0.0 {
                right = new_right;
                right_at = i;
            } else {
                // it would cross the left side: the left end is a corner
                turn(&mut corners, left, crowd);
                apex = left;
                right = left;
                let apex_at = left_at;
                right_at = apex_at;
                i = apex_at + 1;
                continue;
            }
        }
        if area2(apex, left, new_left) <= 0.0 {
            // the left side can swing in (or stay)
            if apex == left || area2(apex, right, new_left) > 0.0 {
                left = new_left;
                left_at = i;
            } else {
                // it would cross the right side: the right end is a corner
                turn(&mut corners, right, crowd);
                apex = right;
                left = right;
                let apex_at = right_at;
                left_at = apex_at;
                i = apex_at + 1;
                continue;
            }
        }
        crowd.path("funnel", &[left, apex, right], false, "frontier");
        i += 1;
    }
    crowd.path("funnel", &[], false, None);
    turn(&mut corners, gates[gates.len() - 1].0, crowd);
    corners
}

/// Newton's method from above: each step lands nearer the root, until it stops getting smaller.
fn square_root(x: f64) -> f64 {
    if x <= 0.0 {
        return 0.0;
    }
    let mut r = if x > 1.0 { x } else { 1.0 };
    loop {
        let next = 0.5 * (r + x / r);
        if next >= r {
            return r;
        }
        r = next;
    }
}

/// The length of a path, with square roots by Newton's method.
fn length(points: &[Point]) -> f64 {
    let mut total = 0.0;
    for k in 0..points.len().saturating_sub(1) {
        let a = points[k];
        let b = points[k + 1];
        total += square_root((b.0 - a.0) * (b.0 - a.0) + (b.1 - a.1) * (b.1 - a.1));
    }
    total
}

/// The number to one decimal place, written the same way in every language.
fn decimal(value: f64) -> String {
    let tenths = (value * 10.0 + 0.5) as i64;
    format!("{}.{}", tenths / 10, tenths % 10)
}

struct Agent {
    name: String,
    r: i64,
    c: i64,
}

pub fn run(input: &Json, t: &Tracer) {
    t.legend("target", "Goal");
    t.legend("frontier", "Funnel");
    t.legend("path", "Taut path");
    t.legend("visited", "Cells walked");
    t.legend("rejected", "Wall");
    let cells = input["map"].as_string_vec();
    let (rows, cols) = (cells.len() as i64, cells[0].len() as i64);
    let mut goal: Cell = (0, 0);
    for r in (0..rows).rev() {
        for c in (0..cols).rev() {
            if cell(&cells, r, c) == b'G' {
                goal = (r, c);
            }
        }
    }
    let mut agents = Vec::new();
    for name in "ABCDEF".bytes() {
        for r in 0..rows {
            for c in 0..cols {
                if cell(&cells, r, c) == name {
                    agents.push(Agent { name: (name as char).to_string(), r, c });
                }
            }
        }
    }
    let mut cost = t.grid("cost", &Json::object(vec![("cells", input["map"].clone())]));
    let mut crowd = t.plane(
        "crowd",
        &Json::object(vec![
            ("x_min", Json::from(-0.5)),
            ("x_max", Json::from(cols as f64 - 0.5)),
            ("y_min", Json::from(-0.5)),
            ("y_max", Json::from(rows as f64 - 0.5)),
        ]),
    );
    for r in 0..rows {
        // each run of wall cells along a row is one shaded rectangle
        let mut c = 0;
        while c < cols {
            if cell(&cells, r, c) != b'#' {
                c += 1;
                continue;
            }
            let mut end = c;
            while end + 1 < cols && cell(&cells, r, end + 1) == b'#' {
                end += 1;
            }
            let (y, from, to) = ((rows - 1 - r) as f64, c as f64 - 0.5, end as f64 + 0.5);
            crowd.path_fill(
                &format!("wall {}.{}", r + 1, c + 1),
                &[(from, y - 0.5), (to, y - 0.5), (to, y + 0.5), (from, y + 0.5)],
                false,
                "rejected",
                true,
            );
            c = end + 1;
        }
    }
    let goal_dot = crowd.add_with(goal.1, rows - 1 - goal.0, "goal", "diamond");
    crowd.mark(goal_dot, "target");
    let mut dots = Vec::new();
    for agent in &agents {
        dots.push(crowd.add_with(agent.c, rows - 1 - agent.r, agent.name.as_str(), "dot"));
    }
    cost.mark(goal.0, goal.1, "target");

    t.note("One breadth-first search, outwards from the goal, gives every cell its distance to the goal");
    let dist = distances(&cells, goal, &mut cost);
    let mut searched = 0;
    for row in &dist {
        for &d in row {
            if d >= 0 {
                searched += 1;
            }
        }
    }
    crowd.set_field(
        SHARP * cols,
        SHARP * rows,
        |x, y| at(&dist, rows - 1 - (rows - 1).min((y + 0.5) as i64), (cols - 1).min((x + 0.5) as i64)) as f64,
        false,
    );
    t.note("Each cell points to its nearest neighbour: the flow field");
    let arrow = flow(&dist, &mut cost);

    t.note("Every agent follows the arrow under it, all at once");
    let mut place: Vec<Cell> = agents.iter().map(|agent| (agent.r, agent.c)).collect();
    let mut route = vec![place[0]];
    let mut moving = true;
    let mut tick = 0;
    while moving {
        moving = false;
        tick += 1;
        for k in 0..agents.len() {
            let (r, c) = place[k];
            if at(&dist, r, c) > 0 {
                let (dr, dc) = STEPS[at(&arrow, r, c) as usize];
                place[k] = (r + dr, c + dc);
                crowd.move_to(dots[k], c + dc, rows - 1 - (r + dr));
                moving = true;
                if k == 0 {
                    route.push(place[k]);
                }
            }
        }
        t.set("tick", tick);
    }

    let chart = t.plot_with(
        "cells searched",
        &["A* for each agent"],
        "agents",
        "cells",
        &PlotOptions { steps: &["A* for each agent"], ..Default::default() },
    );
    chart.reference("one flow field", searched);
    let mut total = 0;
    chart.add("A* for each agent", 0, 0);
    for (k, agent) in agents.iter().enumerate() {
        total += a_star(&cells, (agent.r, agent.c), goal);
        chart.add("A* for each agent", (k + 1) as f64, total);
    }
    t.set("flow field cells", searched);
    t.set("A* cells", total);

    let name = &agents[0].name;
    let walked = route.len() - 1;
    t.note(format!("Agent {name} walked {walked} steps along cell centres; pull that path tight"));
    let centres: Vec<Point> = route.iter().map(|&(r, c)| (c as f64, (rows - 1 - r) as f64)).collect();
    crowd.path("cells walked", &centres, false, "visited");
    let corners = funnel(&portals(&route, rows), &crowd);
    let bends = corners.len() as i64 - 2;
    t.note(format!(
        "Taut path: {}{}{} long instead of {}",
        bends,
        if bends == 1 { " corner, " } else { " corners, " },
        decimal(length(&corners)),
        walked
    ));
}
