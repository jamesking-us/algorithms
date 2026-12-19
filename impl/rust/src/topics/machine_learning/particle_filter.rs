//! Particle filter: locate a robot in a corridor by keeping many guesses, weighting them by what it senses and resampling.
//!
//! The robot knows the map, where the doors are, but not where it starts. Each particle is a guess at its
//! position. Every step repeats three things. Move: each particle moves as the robot says it moved, plus some
//! random slip. Weight: the robot measures its distance to the nearest door, and each particle is weighted by
//! how likely that reading would be if the robot stood where the particle is. Resample: a new set of particles
//! is drawn from the old, each chosen with probability proportional to its weight, so unlikely guesses die out
//! and likely ones multiply.

use algoviz::prelude::*;

/// The distance from x to the closest door.
fn nearest_door(doors: &[f64], x: f64) -> f64 {
    let mut best = -1.0;
    for &door in doors {
        let d = if door > x { door - x } else { x - door };
        if best < 0.0 || d < best {
            best = d;
        }
    }
    best
}

/// How likely the reading is from position x: a bell curve around the true distance to the nearest door.
fn likelihood(doors: &[f64], x: f64, reading: f64, noise: f64) -> f64 {
    let error = reading - nearest_door(doors, x);
    fmath::exp(-(error * error) / (2.0 * noise * noise))
}

/// Systematic resampling: n evenly spaced pointers, one random offset, walked along the running total of weights.
fn resample(weights: &[f64], prng: &mut Prng) -> Vec<usize> {
    let n = weights.len();
    let mut total = 0.0;
    for &w in weights {
        total += w;
    }
    let step = total / n as f64;
    let mut pointer = prng.next_double() * step;
    let mut chosen = Vec::new();
    let mut running = weights[0];
    let mut i = 0;
    for _ in 0..n {
        while pointer > running && i < n - 1 {
            i += 1;
            running += weights[i];
        }
        chosen.push(i);
        pointer += step;
    }
    chosen
}

pub fn run(input: &Json, t: &Tracer) {
    t.legend("target", "Robot");
    t.legend("path", "Door");
    let mut plane = t.plane("corridor", &input["plane"]);
    let length = plane.x_max();
    let doors = input["doors"].as_f64_vec();
    for (d, &door) in doors.iter().enumerate() {
        plane.path(&format!("door {}", d + 1), &[(door, 0.0), (door, plane.y_max())], false, "path");
    }
    let mut prng = Prng::new(input["seed"].as_u64());
    let count = input["particles"].as_usize();
    let noise = input["sensor_noise"].as_f64();
    let slip = input["motion_noise"].as_f64();
    let resampling = input["resample"].as_bool();

    // With no idea where the robot is, the particles start spread evenly along the corridor, all equally likely.
    // A particle's height on the picture is its weight, as a fraction of the heaviest one's.
    let mut xs = Vec::new();
    let mut weights = Vec::new();
    let mut particles = Vec::new();
    for k in 0..count {
        let x = (k as f64 + 0.5) * length / count as f64;
        xs.push(x);
        weights.push(1.0);
        particles.push(plane.add(x, 1.0));
    }
    let mut robot_x = input["start"].as_f64();
    let robot = plane.add_with(robot_x, 0.0, "robot", "diamond");
    plane.mark(robot, "target");
    if !resampling {
        t.note("Without resampling the particles never move to where the evidence points; only their weights change");
    }

    let moves = input["moves"].as_array();
    for step in 1..=moves.len() {
        t.set("step", step);
        // Move: the robot moves, and every particle makes the same move with its own random slip.
        let movement = moves[step - 1].as_f64();
        robot_x += movement;
        plane.move_to(robot, robot_x, 0.0);
        for k in 0..count {
            let slip_k = prng.next_gaussian() * slip;
            let x = (xs[k] + movement + slip_k).clamp(0.0, length);
            xs[k] = x;
            plane.move_to(particles[k], x, weights[k]);
        }

        // Weight: the robot reads its distance to the nearest door, with noise, and each weight is
        // multiplied by how well its particle explains the reading.
        let error = prng.next_gaussian() * noise;
        let reading = (nearest_door(&doors, robot_x) + error).max(0.0);
        t.set("reading", reading);
        let mut heaviest = 0.0;
        for k in 0..count {
            weights[k] *= likelihood(&doors, xs[k], reading, noise);
            if weights[k] > heaviest {
                heaviest = weights[k];
            }
        }
        if heaviest == 0.0 {
            t.note("No particle explains the reading at all; the weights are reset to equal");
            heaviest = 1.0;
            weights = vec![1.0; count];
        }
        let mut total = 0.0;
        let mut squares = 0.0;
        let mut estimate = 0.0;
        for k in 0..count {
            weights[k] /= heaviest; // only the ratios matter; this keeps them from underflowing
            plane.move_to(particles[k], xs[k], weights[k]);
            total += weights[k];
            squares += weights[k] * weights[k];
            estimate += weights[k] * xs[k];
        }
        t.set("estimate", estimate / total);
        t.set("effective particles", total * total / squares);

        // Resample: draw a new generation in proportion to the weights; they all weigh the same again.
        if resampling {
            let chosen = resample(&weights, &mut prng);
            xs = chosen.iter().map(|&i| xs[i]).collect();
            weights = vec![1.0; count];
            for k in 0..count {
                plane.move_to(particles[k], xs[k], 1.0);
            }
        }
    }
}
