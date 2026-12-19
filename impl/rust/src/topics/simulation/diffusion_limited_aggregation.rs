//! Diffusion-limited aggregation: random walkers that stick to a growing cluster build a branching tree.
//!
//! Start with a seed. Release a walker at a random cell on the edge of the grid and let it step to a random
//! neighbouring cell until it lands next to the cluster; there it sticks (with some probability; otherwise it
//! walks on) and becomes part of the cluster. A walker that steps off the grid is lost. Tips of the cluster catch
//! walkers before they can reach the fjords between the branches, so the tips grow fastest.

use algoviz::prelude::*;

type Cell = (i64, i64);
type Cluster = Vec<Vec<bool>>;

const STEPS: [(i64, i64); 4] = [(-1, 0), (0, 1), (1, 0), (0, -1)];

/// The cells on the edge of the grid, clockwise from the top left corner.
fn border(rows: i64, cols: i64) -> Vec<Cell> {
    let mut cells = Vec::new();
    for c in 0..cols {
        cells.push((0, c));
    }
    for r in 1..rows {
        cells.push((r, cols - 1));
    }
    if rows > 1 {
        for c in (0..cols - 1).rev() {
            cells.push((rows - 1, c));
        }
    }
    if cols > 1 {
        for r in (1..rows - 1).rev() {
            cells.push((r, 0));
        }
    }
    cells
}

/// Whether a cell next to (r, c) belongs to the cluster.
fn touches(stuck: &Cluster, r: i64, c: i64) -> bool {
    for (dr, dc) in STEPS {
        let rr = r + dr;
        let cc = c + dc;
        if 0 <= rr
            && rr < stuck.len() as i64
            && 0 <= cc
            && cc < stuck[0].len() as i64
            && stuck[rr as usize][cc as usize]
        {
            return true;
        }
    }
    false
}

/// Follow one walker from `start`. Returns where it stuck and the steps it took, or nothing if it was lost.
fn walk(grid: &TracedGrid, stuck: &Cluster, start: Cell, stickiness: f64, prng: &mut Prng) -> Option<(i64, i64, i64)> {
    let (mut r, mut c) = start;
    let mut steps = 0;
    grid.mark(r, c, "active");
    loop {
        if touches(stuck, r, c) && (stickiness >= 1.0 || prng.next_double() < stickiness) {
            return Some((r, c, steps));
        }
        let (dr, dc) = STEPS[prng.next_int(4usize)];
        steps += 1;
        let rr = r + dr;
        let cc = c + dc;
        let rows = grid.rows() as i64;
        let cols = grid.cols() as i64;
        if 0 <= rr && rr < rows && 0 <= cc && cc < cols && stuck[rr as usize][cc as usize] {
            continue; // the cluster is solid: the walker stays where it is
        }
        grid.mark(r, c, "idle");
        r = rr;
        c = cc;
        if !(0 <= r && r < rows && 0 <= c && c < cols) {
            return None;
        }
        grid.mark(r, c, "active");
    }
}

/// Grow the cluster from the seeds, releasing walkers from random cells of `release`, until `particles` walkers
/// have stuck or one sticks on a release cell. Only the first `detailed` walkers are followed step by step; after
/// that only where each one sticks is shown.
#[allow(clippy::too_many_arguments)]
fn aggregate(
    grid: &mut TracedGrid,
    t: &Tracer,
    seeds: &[Cell],
    release: &[Cell],
    particles: i64,
    stickiness: f64,
    detailed: i64,
    prng: &mut Prng,
) -> Cluster {
    let mut stuck = vec![vec![false; grid.cols()]; grid.rows()];
    for &(r, c) in seeds {
        stuck[r as usize][c as usize] = true;
        grid.mark(r, c, "pivot");
    }
    let mut released = 0;
    let mut count = 0;
    while count < particles {
        if released == detailed {
            t.note("From here on only where each walker sticks is shown; the walks themselves are skipped.");
        }
        if released >= detailed {
            t.pause();
        }
        released += 1;
        let start = release[prng.next_int(release.len())];
        let end = walk(grid, &stuck, start, stickiness, prng);
        let Some((r, c, steps)) = end else {
            // lost off the edge
            t.set("walkers released", released); // not shown while paused
            t.resume();
            continue;
        };
        t.resume();
        t.set("walkers released", released);
        stuck[r as usize][c as usize] = true;
        count += 1;
        grid.set(r, c, count);
        grid.mark(r, c, "done");
        t.set("stuck", count);
        t.set("steps", steps);
        if release.contains(&(r, c)) {
            t.note(
                "The cluster has reached the cells where walkers start: from now on they would stick at once. Stop.",
            );
            break;
        }
    }
    stuck
}

pub fn run(input: &Json, t: &Tracer) {
    t.legend("pivot", "Seed");
    t.legend("done", "Stuck: part of the cluster");
    t.legend("active", "Walker");
    let rows = input["rows"].as_i64();
    let cols = input["cols"].as_i64();
    let mut cells = Vec::new();
    for _ in 0..rows {
        cells.push(Json::from(".".repeat(cols as usize)));
    }
    let mut grid = t.grid("world", &Json::object(vec![("cells", Json::Array(cells))]));
    let mut seeds = Vec::new();
    let mut release = Vec::new();
    if input["seed"].as_str() == "centre" {
        // walkers start anywhere on the edge
        seeds.push((rows / 2, cols / 2));
        release = border(rows, cols);
    } else {
        // the bottom row, like frost growing on a window ledge; walkers start on the top row
        for c in 0..cols {
            seeds.push((rows - 1, c));
            release.push((0, c));
        }
    }
    let mut prng = Prng::new(input["random"].as_i64() as u64);
    aggregate(
        &mut grid,
        t,
        &seeds,
        &release,
        input["particles"].as_i64(),
        input["stickiness"].as_f64(),
        input["detailed"].as_i64(),
        &mut prng,
    );
}
