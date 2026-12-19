//! Poisson-disc sampling (Bridson's algorithm): random points, no two closer than r, packed until no more fit.
//!
//! An active list holds the points that may still have room around them. Repeatedly pick one at random and throw
//! up to k candidates into the ring between r and 2r around it. A candidate is kept if no point lies within r of
//! it; then it becomes active too. If all k candidates fail, the point is retired. A background grid of cells of
//! side r / sqrt(2) holds at most one point per cell, so checking a candidate means looking at the 5 by 5 cells
//! around it, not at every point.

use std::f64::consts::{SQRT_2, TAU};

use algoviz::prelude::*;

/// Twenty-four points round a circle.
fn ring(x: f64, y: f64, radius: f64) -> Vec<(f64, f64)> {
    let mut points = Vec::new();
    for k in 0..24 {
        points.push((x + radius * fmath::cos(TAU * k as f64 / 24.0), y + radius * fmath::sin(TAU * k as f64 / 24.0)));
    }
    points
}

/// The background grid of the sampler; the plane and the grid it draws on are passed to each call.
struct Sampler {
    radius: f64,
    cell: f64,
    owner: Vec<Vec<Option<usize>>>, // owner[j][i]: the point in a cell
}

impl Sampler {
    fn new(background: &TracedGrid, radius: f64, cell: f64) -> Sampler {
        Sampler { radius, cell, owner: vec![vec![None; background.cols()]; background.rows()] }
    }

    /// A point closer than r to (x, y), or nothing. Only the 5 by 5 cells around its cell can hold one.
    fn conflict(&self, plane: &TracedPlane, x: f64, y: f64) -> Option<usize> {
        let (i, j) = self.cell_of(plane, x, y);
        let rows = self.owner.len() as i64;
        let cols = self.owner[0].len() as i64;
        for jj in (j - 2).max(0)..(j + 3).min(rows) {
            for ii in (i - 2).max(0)..(i + 3).min(cols) {
                if let Some(q) = self.owner[jj as usize][ii as usize] {
                    let dx = plane.x(q) - x;
                    let dy = plane.y(q) - y;
                    if dx * dx + dy * dy < self.radius * self.radius {
                        return Some(q);
                    }
                }
            }
        }
        None
    }

    /// Add a point, record it in its background cell and make it active.
    fn keep(&mut self, plane: &mut TracedPlane, background: &mut TracedGrid, x: f64, y: f64) -> usize {
        let p = plane.add(x, y);
        let (i, j) = self.cell_of(plane, x, y);
        self.owner[j as usize][i as usize] = Some(p);
        background.set(background.rows() as i64 - 1 - j, i, p); // the grid's top row is the top of the plane
        plane.mark(p, "frontier");
        p
    }

    /// The background cell (column i, row j counted from the bottom) that holds the position.
    fn cell_of(&self, plane: &TracedPlane, x: f64, y: f64) -> (i64, i64) {
        (((x - plane.x_min()) / self.cell) as i64, ((y - plane.y_min()) / self.cell) as i64)
    }
}

/// Bridson's algorithm. Returns the points, in the order they were kept.
fn poisson_disc(
    plane: &mut TracedPlane,
    background: &mut TracedGrid,
    t: &Tracer,
    radius: f64,
    tries: i64,
    prng: &mut Prng,
) -> Vec<usize> {
    let mut sampler = Sampler::new(background, radius, radius / SQRT_2);
    let width = plane.x_max() - plane.x_min();
    let height = plane.y_max() - plane.y_min();
    let mut x = plane.x_min() + prng.next_double() * width;
    let mut y = plane.y_min() + prng.next_double() * height;
    let mut points = vec![sampler.keep(plane, background, x, y)];
    let mut active = vec![points[0]];
    t.set("active", active.len());
    while !active.is_empty() {
        let k = prng.next_int(active.len());
        let p = active[k];
        plane.mark(p, "active");
        plane.path("inner", &ring(plane.x(p), plane.y(p), radius), true, "active");
        plane.path("outer", &ring(plane.x(p), plane.y(p), 2.0 * radius), true, "active");
        let mut found = false;
        let mut thrown = Vec::new(); // candidates that failed, removed together at the end of the round
        for _ in 0..tries {
            let angle = TAU * prng.next_double();
            let distance = radius * (1.0 + prng.next_double());
            x = plane.x(p) + distance * fmath::cos(angle);
            y = plane.y(p) + distance * fmath::sin(angle);
            if !(plane.x_min() <= x && x < plane.x_max() && plane.y_min() <= y && y < plane.y_max()) {
                continue; // outside the plane: a wasted try
            }
            let Some(q) = sampler.conflict(plane, x, y) else {
                points.push(sampler.keep(plane, background, x, y));
                active.push(points[points.len() - 1]);
                found = true;
                break;
            };
            let candidate = plane.add(x, y);
            plane.pair(candidate, q); // too close to q
            thrown.push(candidate);
        }
        if !thrown.is_empty() {
            plane.remove_all(&thrown);
        }
        if found {
            plane.mark(p, "frontier");
        } else {
            active.swap_remove(k); // no room around p: retire it
            plane.mark(p, "done");
        }
        t.set("active", active.len());
        t.set("points", points.len());
    }
    plane.path("inner", &[], false, None);
    plane.path("outer", &[], false, None);
    points
}

pub fn run(input: &Json, t: &Tracer) {
    t.legend("frontier", "Active");
    t.legend("active", "Throwing around this point");
    t.legend("done", "Retired: no room left");
    let mut plane = t.plane("plane", &input["plane"]);
    let radius = input["radius"].as_f64();
    let tries = input["tries"].as_i64();
    let cell = radius / SQRT_2;
    let cols = ((plane.x_max() - plane.x_min()) / cell) as usize + 1;
    let rows = ((plane.y_max() - plane.y_min()) / cell) as usize + 1;
    let mut cells = Vec::new();
    for _ in 0..rows {
        cells.push(Json::from(".".repeat(cols)));
    }
    let mut background = t.grid("background", &Json::object(vec![("cells", Json::Array(cells))]));
    t.set("r", radius);
    t.set("k", tries);
    let mut prng = Prng::new(input["seed"].as_i64() as u64);
    poisson_disc(&mut plane, &mut background, t, radius, tries, &mut prng);
}
