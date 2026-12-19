//! Particle swarm: particles fly over a landscape, each drawn to its own best find and to the swarm's.

use algoviz::prelude::*;

struct Hill {
    cx: f64,
    cy: f64,
    tall: f64,
    wide: f64,
}

/// The landscape: a sum of smooth hills. This is what the swarm tries to raise.
fn height(hills: &[Hill], x: f64, y: f64) -> f64 {
    let mut total = 0.0;
    for hill in hills {
        let dx = x - hill.cx;
        let dy = y - hill.cy;
        total += hill.tall * fmath::exp(-(dx * dx + dy * dy) / (2.0 * hill.wide * hill.wide));
    }
    total
}

/// How the swarm flies.
struct Swarm {
    size: usize,
    iterations: i64,
    inertia: f64,
    cognitive: f64,
    social: f64,
}

/// Return the best position any particle visited.
fn particle_swarm(
    plane: &mut TracedPlane,
    chart: &TracedPlot,
    t: &Tracer,
    hills: &[Hill],
    swarm_settings: &Swarm,
    prng: &mut Prng,
) -> (f64, f64) {
    let Swarm { size, iterations, inertia, cognitive, social } = *swarm_settings;
    let mut particles: Vec<usize> = Vec::new();
    let mut vx = vec![0.0; size];
    let mut vy = vec![0.0; size];
    // Each particle remembers the best place it has been. The leader is the particle whose
    // memory is the highest of all, so its memory is the swarm's best.
    let mut best_x: Vec<f64> = Vec::new();
    let mut best_y: Vec<f64> = Vec::new();
    let mut best_height: Vec<f64> = Vec::new();
    let mut leader = 0;
    let mut total = 0.0;
    for i in 0..size {
        let x = plane.x_min() + prng.next_double() * (plane.x_max() - plane.x_min());
        let y = plane.y_min() + prng.next_double() * (plane.y_max() - plane.y_min());
        let particle = plane.add(x, y);
        plane.probe(particle);
        particles.push(particle);
        best_x.push(x);
        best_y.push(y);
        best_height.push(height(hills, x, y));
        total += best_height[i];
        if best_height[i] > best_height[leader] {
            leader = i;
        }
    }
    plane.mark(particles[leader], "active");
    let best = plane.add_with(best_x[leader], best_y[leader], "best", "diamond");
    chart.add("best", 0, best_height[leader]);
    chart.add("mean", 0, total / size as f64);

    for iteration in 1..=iterations {
        t.set("iteration", iteration);
        total = 0.0;
        for i in 0..particles.len() {
            let mut x = plane.x(particles[i]);
            let mut y = plane.y(particles[i]);
            // New velocity: some of the old one, plus a random pull towards the particle's
            // own best place, plus a random pull towards the swarm's best place.
            let mut own = prng.next_double();
            let mut swarm = prng.next_double();
            vx[i] = inertia * vx[i] + cognitive * own * (best_x[i] - x) + social * swarm * (best_x[leader] - x);
            own = prng.next_double();
            swarm = prng.next_double();
            vy[i] = inertia * vy[i] + cognitive * own * (best_y[i] - y) + social * swarm * (best_y[leader] - y);
            // Move, staying on the map.
            x = (x + vx[i]).max(plane.x_min()).min(plane.x_max());
            y = (y + vy[i]).max(plane.y_min()).min(plane.y_max());
            plane.move_to(particles[i], x, y);
            plane.probe(particles[i]);
            let here = height(hills, x, y);
            total += here;

            if here > best_height[i] {
                best_x[i] = x;
                best_y[i] = y;
                best_height[i] = here;
                if here > best_height[leader] {
                    // Another particle has beaten the swarm's best: it becomes the leader.
                    plane.mark(particles[leader], "idle");
                    leader = i;
                    plane.mark(particles[leader], "active");
                }
                if i == leader {
                    plane.move_to(best, x, y);
                }
            }
        }
        chart.add("best", iteration, best_height[leader]);
        chart.add("mean", iteration, total / size as f64);
    }

    plane.mark(best, "path");
    (best_x[leader], best_y[leader])
}

pub fn run(input: &Json, t: &Tracer) {
    let hills: Vec<Hill> = input["hills"]
        .as_array()
        .iter()
        .map(|hill| Hill { cx: hill[0].as_f64(), cy: hill[1].as_f64(), tall: hill[2].as_f64(), wide: hill[3].as_f64() })
        .collect();
    let mut plane = t.plane("landscape", &input["plane"]);
    plane.set_field(33, 33, |x, y| height(&hills, x, y), true);
    let chart = t.plot("height", &["best", "mean"], "iteration", "height");
    let mut prng = Prng::new(input["seed"].as_u64());
    let swarm = Swarm {
        size: input["particles"].as_usize(),
        iterations: input["iterations"].as_i64(),
        inertia: input["inertia"].as_f64(),
        cognitive: input["cognitive"].as_f64(),
        social: input["social"].as_f64(),
    };
    particle_swarm(&mut plane, &chart, t, &hills, &swarm, &mut prng);
}
