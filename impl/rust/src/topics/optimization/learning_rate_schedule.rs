//! Warm-up and learning-rate schedules: the same optimiser and the same peak rate, with the rate changed over time.
//!
//! Gradient descent with momentum walks down a valley whose walls are steep where the walk starts and gentle
//! near the bottom. Every slope it measures has noise added, as a slope measured on a small batch of data has.
//! Each schedule is run from the same start with the same noise: constant, warm-up (the rate climbs from zero),
//! warm-up then cosine decay (it then falls back to zero), and step decay (it is cut at fixed steps).

use algoviz::prelude::*;

/// With dx and dy measured from (cx, cy), f = a·dx² + b·dy² + q·dy⁴: a long valley along x whose walls
/// (the dy⁴ term) get steeper the further out you are.
struct Surface {
    cx: f64,
    cy: f64,
    a: f64,
    b: f64,
    q: f64,
}

impl Surface {
    fn new(spec: &Json) -> Surface {
        Surface {
            cx: spec[0].as_f64(),
            cy: spec[1].as_f64(),
            a: spec[2].as_f64(),
            b: spec[3].as_f64(),
            q: spec[4].as_f64(),
        }
    }

    /// The function to minimise. Lower is better.
    fn value(&self, x: f64, y: f64) -> f64 {
        let dx = x - self.cx;
        let dy = y - self.cy;
        self.a * dx * dx + self.b * dy * dy + self.q * dy * dy * dy * dy
    }

    /// The slope at a position: how fast the value rises along x and along y.
    fn gradient(&self, x: f64, y: f64) -> (f64, f64) {
        let dx = x - self.cx;
        let dy = y - self.cy;
        (2.0 * self.a * dx, 2.0 * self.b * dy + 4.0 * self.q * dy * dy * dy)
    }
}

/// The trail of each schedule is drawn in the colour its line has on the charts.
const TRAIL_COLOURS: [&str; 4] = ["tree", "active", "done", "pivot"];

/// The learning rate a schedule gives at a step (steps are numbered from 1).
fn rate_at(schedule: &str, step: i64, steps: i64, peak: f64, warmup: i64) -> f64 {
    if schedule == "constant" {
        return peak;
    }
    if schedule == "step decay" {
        // Cut to 30% at one third of the run and again at two thirds.
        if 3 * step > 2 * steps {
            return peak * 0.09;
        }
        if 3 * step > steps {
            return peak * 0.3;
        }
        return peak;
    }
    if step <= warmup {
        return peak * step as f64 / warmup as f64; // climbing in equal steps to the peak
    }
    if schedule == "warm-up" {
        return peak;
    }
    // "warm-up + cosine": half a cosine wave from the peak down to zero at the last step.
    let progress = (step - warmup) as f64 / (steps - warmup) as f64;
    peak * 0.5 * (1.0 + fmath::cos(fmath::PI * progress))
}

/// The run's settings that every schedule shares.
struct Settings {
    steps: i64,
    peak: f64,
    warmup: i64,
    every: i64,
}

/// Whether a step's rate goes on the chart: the first and last steps, both ends of every flat stretch,
/// a peak, and every `every`-th step of a slope. That is enough to draw each schedule's true shape.
fn is_drawn(schedule: &str, step: i64, settings: &Settings) -> bool {
    let Settings { steps, peak, warmup, every } = *settings;
    if step == 1 || step == steps {
        return true;
    }
    let here = rate_at(schedule, step, steps, peak, warmup);
    let before = rate_at(schedule, step - 1, steps, peak, warmup);
    let after = rate_at(schedule, step + 1, steps, peak, warmup);
    if here == before && here == after {
        return false;
    }
    if here == before || here == after {
        return true;
    }
    if here > before && here > after {
        return true;
    }
    step % every == 0
}

fn clamp(value: f64, low: f64, high: f64) -> f64 {
    if value < low {
        low
    } else if value > high {
        high
    } else {
        value
    }
}

/// One run of gradient descent with momentum.
struct Walker {
    x: f64,
    y: f64,
    vx: f64,
    vy: f64,
    momentum: f64,
}

impl Walker {
    fn new(start_x: f64, start_y: f64, keep: f64) -> Walker {
        Walker { x: start_x, y: start_y, vx: 0.0, vy: 0.0, momentum: keep }
    }

    fn step(&mut self, gx: f64, gy: f64, rate: f64, plane: &TracedPlane) {
        self.vx = self.momentum * self.vx - rate * gx;
        self.vy = self.momentum * self.vy - rate * gy;
        // A step that would leave the map stops at its edge.
        self.x = clamp(self.x + self.vx, plane.x_min(), plane.x_max());
        self.y = clamp(self.y + self.vy, plane.y_min(), plane.y_max());
    }
}

/// A value in thousandths, rounded, so that small values can be read.
fn per_mille(x: f64) -> i64 {
    (x * 1000.0 + 0.5) as i64
}

fn joined(names: &[String]) -> String {
    names.join(", ")
}

pub fn run(input: &Json, t: &Tracer) {
    let surface = Surface::new(&input["surface"]);
    let schedules = input["schedules"].as_string_vec();
    let settings = Settings {
        steps: input["steps"].as_i64(),
        peak: input["peak"].as_f64(),
        warmup: input["warmup"].as_i64(),
        every: input["every"].as_i64(),
    };
    let Settings { steps, peak, warmup, every } = settings;
    let noise_size = input["noise"].as_f64();
    let mut prng = Prng::new(input["seed"].as_u64());
    // The same noise for every schedule: one pair of numbers per step.
    let mut noise = Vec::new();
    for _ in 0..steps {
        let nx = prng.next_gaussian();
        let ny = prng.next_gaussian();
        noise.push((noise_size * nx, noise_size * ny));
    }

    let mut plane = t.plane("valley", &input["plane"]);
    plane.set_field(33, 33, |x, y| surface.value(x, y), false);
    let rates = t.plot("rate", &schedules, "step", "learning rate");
    t.set("peak rate", peak);
    // What each schedule will do to the rate, drawn in full before any walk starts.
    for name in &schedules {
        for step in 1..=steps {
            if is_drawn(name, step, &settings) {
                rates.add(name, step, rate_at(name, step, steps, peak, warmup));
            }
        }
    }
    let chart = t.plot("value", &schedules, "step", "value");

    let count = schedules.len();
    let start_x = input["start"][0].as_f64();
    let start_y = input["start"][1].as_f64();
    let mut walkers = Vec::new();
    let mut points = Vec::new();
    for k in 0..count {
        let walker = Walker::new(start_x, start_y, input["momentum"].as_f64());
        let point = plane.add_with(walker.x, walker.y, schedules[k].as_str(), "dot");
        plane.group(point, k);
        plane.path(&schedules[k], &[(walker.x, walker.y)], false, TRAIL_COLOURS[k % 4]);
        chart.add(&schedules[k], 0, surface.value(walker.x, walker.y));
        walkers.push(walker);
        points.push(point);
    }

    let tail = if steps >= 5 { steps / 5 } else { 1 }; // the last fifth of the run, where a good schedule has settled
    let mut tail_total = vec![0.0; count];
    let mut worst = vec![0.0; count]; // the highest value each run reaches after the start
    for step in 1..=steps {
        let shown = step % every == 0 || step == steps;
        if shown {
            t.set("step", step);
        }
        for k in 0..count {
            let walker = &mut walkers[k];
            let rate = rate_at(&schedules[k], step, steps, peak, warmup);
            let (gx, gy) = surface.gradient(walker.x, walker.y);
            let (noise_x, noise_y) = noise[step as usize - 1];
            walker.step(gx + noise_x, gy + noise_y, rate, &plane);
            let height = surface.value(walker.x, walker.y);
            if height > worst[k] {
                worst[k] = height;
            }
            if step > steps - tail {
                tail_total[k] += height;
            }
            if shown {
                plane.move_to(points[k], walker.x, walker.y);
                plane.extend(&schedules[k], walker.x, walker.y);
                chart.add(&schedules[k], step, height);
            }
        }
    }

    let start_height = surface.value(start_x, start_y);
    for k in 0..count {
        t.set(format!("{}: highest value x 1000", schedules[k]), per_mille(worst[k]));
        t.set(format!("{}: mean value at the end x 1000", schedules[k]), per_mille(tail_total[k] / tail as f64));
    }
    // A run is "thrown" if it ever climbs to more than twice the value it started at.
    let mut threw = Vec::new();
    let mut kept = Vec::new();
    let mut explained = true; // whether every thrown run started at the peak rate and every other run started below it
    for k in 0..count {
        let at_peak = rate_at(&schedules[k], 1, steps, peak, warmup) == peak;
        if worst[k] > 2.0 * start_height {
            threw.push(schedules[k].clone());
            explained = explained && at_peak;
        } else {
            kept.push(schedules[k].clone());
            explained = explained && !at_peak;
        }
    }
    if !threw.is_empty() && !kept.is_empty() && explained {
        t.note(format!(
            "Starting at the peak rate, the first steps overshoot the steep walls ({}); starting small, they do not ({})",
            joined(&threw),
            joined(&kept)
        ));
    } else if !threw.is_empty() && !kept.is_empty() {
        t.note(format!(
            "Thrown to more than twice the starting value: {}. Not thrown: {}",
            joined(&threw),
            joined(&kept)
        ));
    } else if !threw.is_empty() {
        t.note("Every run here is thrown to more than twice its starting value");
    } else {
        t.note("No run is thrown above twice its starting value");
    }
    let mut best = 0;
    for k in 0..count {
        if tail_total[k] < tail_total[best] {
            best = k;
        }
    }
    if count > 1 {
        t.note(format!(
            "Over the last {tail} steps, {} stays lowest: {} thousandths on average",
            schedules[best],
            per_mille(tail_total[best] / tail as f64)
        ));
    }
}
