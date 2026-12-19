//! Boids: a flock from three local rules, each boid steering by the neighbours it can see.
//!
//! Separation: move away from neighbours that are too close. Alignment: match the neighbours'
//! average velocity. Cohesion: move towards the neighbours' average position. Every boid works out
//! its new velocity from the flock as it was, then all of them move at once. The box wraps around:
//! a boid that leaves on one side comes back on the other.

use std::f64::consts::TAU;

use algoviz::prelude::*;

/// The shorter way across a box that wraps around: a difference between -size/2 and size/2.
fn wrapped(d: f64, size: f64) -> f64 {
    if d > size / 2.0 {
        return d - size;
    }
    if d < -size / 2.0 {
        return d + size;
    }
    d
}

/// A coordinate that has left the box, brought back in on the other side.
fn inside(p: f64, low: f64, high: f64) -> f64 {
    if p >= high {
        return p - (high - low);
    }
    if p < low {
        return p + (high - low);
    }
    p
}

struct Weights {
    separation: f64,
    alignment: f64,
    cohesion: f64,
}

struct Steering {
    vx: f64,
    vy: f64,
    neighbours: Vec<usize>,
}

struct Flock {
    x: Vec<f64>,
    y: Vec<f64>,
    vx: Vec<f64>,
    vy: Vec<f64>,
    points: Vec<usize>,
    speed: f64,
    width: f64,
    height: f64,
}

impl Flock {
    /// `count` boids at random places, flying in random directions.
    fn new(plane: &mut TracedPlane, count: i64, speed: f64, prng: &mut Prng) -> Flock {
        let mut flock = Flock {
            x: Vec::new(),
            y: Vec::new(),
            vx: Vec::new(),
            vy: Vec::new(),
            points: Vec::new(),
            speed,
            width: plane.x_max() - plane.x_min(),
            height: plane.y_max() - plane.y_min(),
        };
        for _ in 0..count {
            let px = plane.x_min() + prng.next_double() * flock.width;
            let py = plane.y_min() + prng.next_double() * flock.height;
            let pvx = (2.0 * prng.next_double() - 1.0) * speed;
            let pvy = (2.0 * prng.next_double() - 1.0) * speed;
            flock.x.push(px);
            flock.y.push(py);
            flock.vx.push(pvx);
            flock.vy.push(pvy);
            flock.points.push(plane.add(px, py));
        }
        flock
    }

    fn size(&self) -> usize {
        self.x.len()
    }

    /// The new velocity of boid i, from the boids within `sight`. Also returns those neighbours.
    fn steer(&self, i: usize, sight: f64, personal: f64, weights: &Weights) -> Steering {
        let mut neighbours = Vec::new();
        let (mut away_x, mut away_y) = (0.0, 0.0); // pushes away from boids closer than `personal`
        let (mut toward_x, mut toward_y) = (0.0, 0.0); // the sum of the offsets to the neighbours
        let (mut heading_x, mut heading_y) = (0.0, 0.0); // the sum of the neighbours' velocities
        for j in 0..self.size() {
            if j == i {
                continue;
            }
            let dx = wrapped(self.x[j] - self.x[i], self.width);
            let dy = wrapped(self.y[j] - self.y[i], self.height);
            let d2 = dx * dx + dy * dy; // squared distances: no square root needed to compare them
            if d2 < sight * sight {
                neighbours.push(j);
                toward_x += dx;
                toward_y += dy;
                heading_x += self.vx[j];
                heading_y += self.vy[j];
                if d2 < personal * personal {
                    away_x -= dx;
                    away_y -= dy;
                }
            }
        }
        let mut new_vx = self.vx[i] + weights.separation * away_x;
        let mut new_vy = self.vy[i] + weights.separation * away_y;
        if !neighbours.is_empty() {
            let count = neighbours.len() as f64;
            new_vx += weights.alignment * (heading_x / count - self.vx[i]) + weights.cohesion * (toward_x / count);
            new_vy += weights.alignment * (heading_y / count - self.vy[i]) + weights.cohesion * (toward_y / count);
        }
        Steering { vx: new_vx, vy: new_vy, neighbours }
    }

    /// Keep the direction, at cruising speed: boids turn, but neither stop nor race.
    fn cruise(&self, new_vx: f64, new_vy: f64) -> (f64, f64) {
        let speed2 = new_vx * new_vx + new_vy * new_vy;
        if speed2 == 0.0 {
            return (new_vx, new_vy);
        }
        let scale = self.speed / speed2.sqrt();
        (new_vx * scale, new_vy * scale)
    }

    /// How well the flock is aligned: the length of the summed velocities over the summed speeds, 0 to 1.
    fn order(&self) -> f64 {
        let (mut sum_x, mut sum_y, mut total) = (0.0, 0.0, 0.0);
        for i in 0..self.size() {
            sum_x += self.vx[i];
            sum_y += self.vy[i];
            total += (self.vx[i] * self.vx[i] + self.vy[i] * self.vy[i]).sqrt();
        }
        if total > 0.0 { (sum_x * sum_x + sum_y * sum_y).sqrt() / total } else { 0.0 }
    }
}

/// A hunter that flies straight across the box. Boids within `fear` of it flee.
struct Predator {
    x: f64,
    y: f64,
    vx: f64,
    vy: f64,
    fear: f64,
    flee: f64,
}

/// Sixteen points round a circle, to show how far a boid can see.
fn sight_circle(x: f64, y: f64, radius: f64) -> Vec<(f64, f64)> {
    let mut out = Vec::new();
    for k in 0..16 {
        out.push((x + radius * fmath::cos(TAU * k as f64 / 16.0), y + radius * fmath::sin(TAU * k as f64 / 16.0)));
    }
    out
}

/// Run the flock for `frames` frames. Boid 0 is highlighted, with the neighbours it can see.
#[allow(clippy::too_many_arguments)]
fn boids(
    plane: &mut TracedPlane,
    chart: &TracedPlot,
    t: &Tracer,
    flock: &mut Flock,
    frames: i64,
    sight: f64,
    personal: f64,
    weights: &Weights,
    mut predator: Option<Predator>,
) {
    plane.mark(flock.points[0], "active");
    let mut seen: Vec<usize> = Vec::new();
    let hunter = predator.as_ref().map(|p| plane.add_with(p.x, p.y, "predator", "diamond"));
    plane.path("sight", &sight_circle(flock.x[0], flock.y[0], sight), true, "active");
    chart.add("order", 0, flock.order());
    for frame in 1..=frames {
        t.set("frame", frame);
        let mut new_vx = Vec::new();
        let mut new_vy = Vec::new();
        for i in 0..flock.size() {
            let mut s = flock.steer(i, sight, personal, weights);
            if let Some(p) = &predator {
                let dx = wrapped(p.x - flock.x[i], flock.width);
                let dy = wrapped(p.y - flock.y[i], flock.height);
                if dx * dx + dy * dy < p.fear * p.fear {
                    s.vx -= p.flee * dx; // flee: steer straight away from the predator
                    s.vy -= p.flee * dy;
                }
            }
            let (vx, vy) = flock.cruise(s.vx, s.vy);
            new_vx.push(vx);
            new_vy.push(vy);
            if i == 0 && (!seen.is_empty() || !s.neighbours.is_empty()) {
                plane.mark_all(&seen, "idle");
                seen.clear();
                for &j in &s.neighbours {
                    seen.push(flock.points[j]);
                }
                plane.mark_all(&seen, "frontier");
            }
        }
        // Every boid has decided; now they all move.
        for i in 0..flock.size() {
            flock.vx[i] = new_vx[i];
            flock.vy[i] = new_vy[i];
            flock.x[i] = inside(flock.x[i] + flock.vx[i], plane.x_min(), plane.x_max());
            flock.y[i] = inside(flock.y[i] + flock.vy[i], plane.y_min(), plane.y_max());
            plane.move_to(flock.points[i], flock.x[i], flock.y[i]);
        }
        plane.path("sight", &sight_circle(flock.x[0], flock.y[0], sight), true, "active");
        if let Some(p) = &mut predator {
            p.x = inside(p.x + p.vx, plane.x_min(), plane.x_max());
            p.y = inside(p.y + p.vy, plane.y_min(), plane.y_max());
            plane.move_to(hunter.unwrap(), p.x, p.y);
        }
        chart.add("order", frame, flock.order());
    }
}

pub fn run(input: &Json, t: &Tracer) {
    let mut plane = t.plane("box", &input["plane"]);
    let chart = t.plot("alignment", &["order"], "frame", "order, 0 to 1");
    let mut prng = Prng::new(input["seed"].as_i64() as u64);
    let mut flock = Flock::new(&mut plane, input["boids"].as_i64(), input["speed"].as_f64(), &mut prng);
    let weights = Weights {
        separation: input["separation"].as_f64(),
        alignment: input["alignment"].as_f64(),
        cohesion: input["cohesion"].as_f64(),
    };
    let mut predator = None;
    if input.contains("predator") {
        let spec = &input["predator"];
        predator = Some(Predator {
            x: spec["at"][0].as_f64(),
            y: spec["at"][1].as_f64(),
            vx: spec["velocity"][0].as_f64(),
            vy: spec["velocity"][1].as_f64(),
            fear: spec["fear"].as_f64(),
            flee: spec["flee"].as_f64(),
        });
    }
    boids(
        &mut plane,
        &chart,
        t,
        &mut flock,
        input["frames"].as_i64(),
        input["sight"].as_f64(),
        input["personal"].as_f64(),
        &weights,
        predator,
    );
}
