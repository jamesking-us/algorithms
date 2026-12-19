//! Slime mould simulation: many simple agents that follow and lay a chemical trail, after Jeff Jones's
//! model of Physarum polycephalum.
//!
//! Each agent has a position and a heading. Every step it reads the trail at three sensors, ahead and to
//! either side, turns towards the strongest, moves one cell forward and deposits trail where it lands.
//! Then the trail spreads to neighbouring cells and fades. Agents reinforce the paths other agents made,
//! and unused paths evaporate: a network of trails appears and then prunes itself. Food cells give off
//! trail of their own, which pulls the network towards them.

use std::f64::consts::TAU;

use algoviz::prelude::*;

const HEADINGS: usize = 16; // an agent faces one of sixteen directions, 22.5 degrees apart
const TRACKED: usize = 8; // how many of the agents are drawn as points
const NEAR: f64 = 4.0; // an agent this many cells from a food cell, or closer, counts as near it
const TOP_TENTH: &str = "trail in the strongest tenth of cells"; // the chart's series
const NEAR_FOOD: &str = "agents near food";

type Cells = Vec<(i64, i64)>; // (column, row) pairs

/// The agents and the trail they share, in a square dish of `size` by `size` cells.
struct Colony {
    size: usize,
    reach: f64,    // how far ahead the sensors are, in cells
    spread: usize, // how many headings the side sensors are from straight ahead
    turn: usize,   // how many headings an agent turns at a time
    deposit: f64,
    decay: f64,
    sensing: bool,
    prng: Prng,
    dx: Vec<f64>,
    dy: Vec<f64>,
    x: Vec<f64>,
    y: Vec<f64>,
    heading: Vec<usize>,
    trail: Vec<Vec<f64>>, // trail[row][column]
}

impl Colony {
    #[allow(clippy::too_many_arguments)]
    fn new(
        size: usize,
        agents: i64,
        reach: f64,
        spread: usize,
        turn: usize,
        deposit: f64,
        decay: f64,
        sensing: bool,
        mut prng: Prng,
    ) -> Colony {
        let mut dx = Vec::new();
        let mut dy = Vec::new();
        for h in 0..HEADINGS {
            dx.push(fmath::cos(TAU * h as f64 / HEADINGS as f64));
            dy.push(fmath::sin(TAU * h as f64 / HEADINGS as f64));
        }
        let mut x = Vec::new();
        let mut y = Vec::new();
        let mut heading = Vec::new();
        for _ in 0..agents {
            x.push(prng.next_double() * size as f64);
            y.push(prng.next_double() * size as f64);
            heading.push(prng.next_int(HEADINGS));
        }
        Colony {
            size,
            reach,
            spread,
            turn,
            deposit,
            decay,
            sensing,
            prng,
            dx,
            dy,
            x,
            y,
            heading,
            trail: vec![vec![0.0; size]; size],
        }
    }

    fn agents(&self) -> usize {
        self.x.len()
    }

    /// The trail in the cell at (column, row); row 0 is the bottom of the dish.
    fn trail(&self, column: usize, row: usize) -> f64 {
        self.trail[row][column]
    }

    /// Every agent senses, turns, moves and deposits, in order; then food adds trail, and the trail spreads and fades.
    fn step(&mut self, food: &Cells, food_amount: f64) {
        for i in 0..self.x.len() {
            let heading = self.steer(i);
            let x = self.x[i] + self.dx[heading];
            let y = self.y[i] + self.dy[heading];
            if !self.inside(x, y) {
                // at the wall: stay put and face a random way
                self.heading[i] = self.prng.next_int(HEADINGS);
                continue;
            }
            self.heading[i] = heading;
            self.x[i] = x;
            self.y[i] = y;
            self.trail[y as usize][x as usize] += self.deposit;
        }
        for &(column, row) in food {
            self.trail[row as usize][column as usize] += food_amount;
        }
        self.trail = self.blurred();
    }

    /// The percentage of all the trail that lies in the strongest tenth of the cells.
    fn concentration(&self) -> f64 {
        let mut values = Vec::new();
        for row in &self.trail {
            for &value in row {
                values.push(value);
            }
        }
        values.sort_by(|a, b| a.partial_cmp(b).unwrap());
        let mut total = 0.0;
        for &value in &values {
            total += value;
        }
        if total <= 0.0 {
            return 0.0;
        }
        let mut top = 0.0;
        for k in 0..values.len() / 10 {
            top += values[values.len() - 1 - k];
        }
        100.0 * top / total
    }

    fn inside(&self, x: f64, y: f64) -> bool {
        0.0 <= x && x < self.size as f64 && 0.0 <= y && y < self.size as f64
    }

    /// The trail under agent i's sensor in the given direction; -1 where the sensor is over the edge.
    fn sensed(&self, i: usize, heading: usize) -> f64 {
        let x = self.x[i] + self.reach * self.dx[heading];
        let y = self.y[i] + self.reach * self.dy[heading];
        if !self.inside(x, y) {
            return -1.0;
        }
        self.trail[y as usize][x as usize]
    }

    /// The heading agent i takes this step.
    fn steer(&mut self, i: usize) -> usize {
        let heading = self.heading[i];
        let left = (heading + self.turn) % HEADINGS;
        let right = (heading + HEADINGS - self.turn) % HEADINGS;
        if !self.sensing {
            // a blind agent wanders: straight on, left or right at random
            let choice = self.prng.next_int(3);
            return if choice == 0 {
                heading
            } else if choice == 1 {
                left
            } else {
                right
            };
        }
        let ahead = self.sensed(i, heading);
        let to_left = self.sensed(i, (heading + self.spread) % HEADINGS);
        let to_right = self.sensed(i, (heading + HEADINGS - self.spread) % HEADINGS);
        if ahead > to_left && ahead > to_right {
            return heading;
        }
        if ahead < to_left && ahead < to_right {
            // stronger on both sides: pick one at random
            let choice = self.prng.next_int(2);
            return if choice == 0 { left } else { right };
        }
        if to_left > to_right {
            return left;
        }
        if to_right > to_left {
            return right;
        }
        heading
    }

    /// Each cell becomes the average of the nine cells around it (cells beyond the edge count as empty),
    /// times the decay factor.
    fn blurred(&self) -> Vec<Vec<f64>> {
        let n = self.size as i64;
        let mut fresh = vec![vec![0.0; self.size]; self.size];
        for r in 0..n {
            for c in 0..n {
                let mut total = 0.0;
                for rr in r - 1..r + 2 {
                    for cc in c - 1..c + 2 {
                        if 0 <= rr && rr < n && 0 <= cc && cc < n {
                            total += self.trail[rr as usize][cc as usize];
                        }
                    }
                }
                fresh[r as usize][c as usize] = self.decay * total / 9.0;
            }
        }
        fresh
    }
}

/// The percentage of the agents that are within `NEAR` cells of the centre of a food cell.
fn near_food(colony: &Colony, food: &Cells) -> f64 {
    let mut count = 0;
    for i in 0..colony.agents() {
        let mut close = false;
        for &(column, row) in food {
            let dx = colony.x[i] - (column as f64 + 0.5);
            let dy = colony.y[i] - (row as f64 + 0.5);
            if dx * dx + dy * dy <= NEAR * NEAR {
                close = true;
            }
        }
        if close {
            count += 1;
        }
    }
    100.0 * count as f64 / colony.agents() as f64
}

/// Colour the plane by the trail, clipped at `bright` so that food does not outshine the paths.
#[allow(clippy::too_many_arguments)]
fn show(
    colony: &Colony,
    plane: &mut TracedPlane,
    chart: &TracedPlot,
    points: &[usize],
    food: &Cells,
    bright: f64,
    steps: i64,
    t: &Tracer,
) {
    t.set("step", steps);
    plane.set_field(
        colony.size,
        colony.size,
        |x, y| {
            let mut value = colony.trail(x as usize, y as usize);
            if value > bright {
                value = bright;
            }
            (value * 1000.0 + 0.5) as i64 as f64 / 1000.0
        },
        false,
    );
    for (k, &point) in points.iter().enumerate() {
        plane.move_to(point, colony.x[k] as i64, colony.y[k] as i64);
    }
    chart.add(TOP_TENTH, steps, colony.concentration());
    if !food.is_empty() {
        chart.add(NEAR_FOOD, steps, near_food(colony, food));
    }
}

pub fn run(input: &Json, t: &Tracer) {
    let size = input["size"].as_usize();
    let agents = input["agents"].as_i64();
    let prng = Prng::new(input["seed"].as_i64() as u64);
    let mut colony = Colony::new(
        size,
        agents,
        input["reach"].as_f64(),
        input["spread"].as_usize(),
        input["turn"].as_usize(),
        input["deposit"].as_f64(),
        input["decay"].as_f64(),
        input["sensing"].as_bool(),
        prng,
    );
    let spec = Json::object(vec![
        ("x_min", Json::from(0)),
        ("x_max", Json::from(size - 1)),
        ("y_min", Json::from(0)),
        ("y_max", Json::from(size - 1)),
    ]);
    let mut plane = t.plane("dish", &spec);
    let mut food = Cells::new();
    for cell in input["food"].as_array() {
        food.push((cell[0].as_i64(), cell[1].as_i64()));
    }
    let mut series = vec![TOP_TENTH];
    if !food.is_empty() {
        series.push(NEAR_FOOD);
    }
    let chart = t.plot("gathering", &series, "step", "percent");
    t.set("agents", agents);
    for &(column, row) in &food {
        plane.add_with(column, row, "food", "diamond");
    }
    let mut points = Vec::new();
    for k in 0..TRACKED.min(agents as usize) {
        points.push(plane.add(colony.x[k] as i64, colony.y[k] as i64));
    }
    let bright = input["bright"].as_f64();
    let food_amount = input["food_amount"].as_f64();
    let total = input["steps"].as_i64();
    let show_every = input["show_every"].as_i64();
    show(&colony, &mut plane, &chart, &points, &food, bright, 0, t);
    for steps in 1..=total {
        colony.step(&food, food_amount);
        if steps % show_every == 0 || steps == total {
            show(&colony, &mut plane, &chart, &points, &food, bright, steps, t);
        }
    }
}
