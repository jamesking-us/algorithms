//! Denoising diffusion: destroy a shape with noise a little at a time, then make new samples by undoing it.
//!
//! Forward, each step shrinks every point slightly and adds Gaussian noise, until the shape is a blob.
//! Backward, generation starts from fresh noise and steps back; each step needs the score, the direction in
//! which the noised data are more likely. A real model learns the score with a network. Here the data are a
//! few known points, so the noised data are exactly a mixture of Gaussians and its score is computed in closed
//! form: no network is trained.

use algoviz::prelude::*;

type Points = Vec<(f64, f64)>;

/// Newton's method for the square root, written out so every language rounds the same way.
/// Not inlined: rustc 1.100 in a non-incremental release build (as in CI) unrolls the 60 steps at every
/// call site and takes over an hour to compile this file.
#[inline(never)]
fn square_root(x: f64) -> f64 {
    if x <= 0.0 {
        return 0.0;
    }
    let mut guess = if x > 1.0 { x } else { 1.0 };
    for _ in 0..60 {
        guess = 0.5 * (guess + x / guess);
    }
    guess
}

/// How much noise each step adds. beta[t] rises in a straight line; signal[t] is what is left of the data.
struct Schedule {
    beta: Vec<f64>,   // index 0 is the clean data: no noise yet
    signal: Vec<f64>, // the product of (1 - beta) so far, usually written alpha-bar
}

impl Schedule {
    fn new(steps: i64, first: f64, last: f64) -> Schedule {
        let mut beta = vec![0.0];
        let mut signal = vec![1.0];
        for t in 1..=steps {
            let b = if steps == 1 { first } else { first + (last - first) * (t - 1) as f64 / (steps - 1) as f64 };
            beta.push(b);
            signal.push(signal[signal.len() - 1] * (1.0 - b));
        }
        Schedule { beta, signal }
    }
}

/// One forward step: keep sqrt(1 - beta) of the point and add noise of variance beta.
fn noise_step(x: f64, y: f64, beta: f64, prng: &mut Prng) -> (f64, f64) {
    let keep = square_root(1.0 - beta);
    let spread = square_root(beta);
    let noise_x = prng.next_gaussian();
    let noise_y = prng.next_gaussian();
    (keep * x + spread * noise_x, keep * y + spread * noise_y)
}

/// The exact score of the noised data at (x, y): the slope of the log of their density.
/// After noising, data point d is a Gaussian centred on sqrt(signal) * d with variance 1 - signal. The score
/// of that mixture points from (x, y) towards a weighted average of the centres, nearer ones weighing more.
fn score(x: f64, y: f64, data: &Points, signal: f64) -> (f64, f64) {
    let scale = square_root(signal);
    let variance = 1.0 - signal;
    let mut exponents = Vec::new();
    for d in data {
        let dx = x - scale * d.0;
        let dy = y - scale * d.1;
        exponents.push(-(dx * dx + dy * dy) / (2.0 * variance));
    }
    let mut top = exponents[0];
    for &e in &exponents {
        if top < e {
            top = e;
        }
    }
    let mut total = 0.0;
    let mut mean_x = 0.0;
    let mut mean_y = 0.0;
    for k in 0..data.len() {
        let weight = fmath::exp(exponents[k] - top);
        total += weight;
        mean_x += weight * scale * data[k].0;
        mean_y += weight * scale * data[k].1;
    }
    ((mean_x / total - x) / variance, (mean_y / total - y) / variance)
}

/// One backward step from level t to t - 1: move along the score, undo the shrinking, add a little noise back.
fn denoise_step(x: f64, y: f64, data: &Points, schedule: &Schedule, t: usize, prng: &mut Prng) -> (f64, f64) {
    let beta = schedule.beta[t];
    let s = score(x, y, data, schedule.signal[t]);
    let grow = square_root(1.0 - beta);
    let mean_x = (x + beta * s.0) / grow;
    let mean_y = (y + beta * s.1) / grow;
    if t == 1 {
        return (mean_x, mean_y); // the last step adds no noise
    }
    let spread = square_root(beta);
    let noise_x = prng.next_gaussian();
    let noise_y = prng.next_gaussian();
    (mean_x + spread * noise_x, mean_y + spread * noise_y)
}

/// The mean squared distance from each point to the nearest data point, shrunk as that noise level shrinks it.
/// At level 0 this is the distance to the data themselves: 0 when every point sits on the shape.
fn distance_to_data(cloud: &Points, data: &Points, signal: f64) -> f64 {
    let scale = square_root(signal);
    let mut total = 0.0;
    for p in cloud {
        let mut best = -1.0;
        for d in data {
            let dx = p.0 - scale * d.0;
            let dy = p.1 - scale * d.1;
            let square = dx * dx + dy * dy;
            if best < 0.0 || square < best {
                best = square;
            }
        }
        total += best;
    }
    total / cloud.len() as f64
}

fn show(plane: &mut TracedPlane, points: &[usize], cloud: &Points) {
    for (i, &point) in points.iter().enumerate() {
        plane.move_to(point, cloud[i].0, cloud[i].1);
    }
}

pub fn run(input: &Json, t: &Tracer) {
    let data: Points = input["data"].as_array().iter().map(|d| (d[0].as_f64(), d[1].as_f64())).collect();
    let steps = input["steps"].as_i64();
    let every = input["every"].as_i64();
    let schedule = Schedule::new(steps, input["beta_first"].as_f64(), input["beta_last"].as_f64());
    let mut prng = Prng::new(input["seed"].as_u64());
    t.legend("target", "Data");
    t.legend("active", "Sample");

    // Forward: the data themselves are noised, step by step.
    let mut noising = t.plane("noising", &input["plane"]);
    let chart =
        t.plot("distance", &["noising", "sampling"], "noise level", "squared distance to the nearest data point");
    let mut cloud = data.clone();
    let mut points = Vec::new();
    for p in &cloud {
        points.push(noising.add(p.0, p.1));
    }
    noising.mark_all(&points, "target");
    t.set("noise level", 0);
    chart.add("noising", 0, 0.0);
    for level in 1..=steps {
        let at = level as usize;
        for p in cloud.iter_mut() {
            *p = noise_step(p.0, p.1, schedule.beta[at], &mut prng);
        }
        if level % every == 0 || level == steps {
            t.set("noise level", level);
            t.set("signal left", schedule.signal[at]);
            show(&mut noising, &points, &cloud);
            chart.add("noising", level, distance_to_data(&cloud, &data, schedule.signal[at]));
        }
    }
    t.note("The shape is gone: what is left is almost pure noise, whatever the data were");

    // Backward: start from fresh noise and step back with the score of the noised data.
    let mut sampling = t.plane("sampling", &input["plane"]);
    let mut shape = Vec::new();
    for d in &data {
        shape.push(sampling.add_with(d.0, d.1, None, "diamond"));
    }
    sampling.mark_all(&shape, "target");
    let count = input["samples"].as_i64();
    let mut drawn = Vec::new();
    for _ in 0..count {
        let x = prng.next_gaussian();
        let y = prng.next_gaussian();
        drawn.push((x, y));
    }
    let mut samples = Vec::new();
    for p in &drawn {
        samples.push(sampling.add(p.0, p.1));
    }
    sampling.mark_all(&samples, "active");
    let last = steps as usize;
    t.set("noise level", steps);
    t.set("signal left", schedule.signal[last]);
    chart.add("sampling", steps, distance_to_data(&drawn, &data, schedule.signal[last]));
    for level in (1..=steps).rev() {
        for p in drawn.iter_mut() {
            *p = denoise_step(p.0, p.1, &data, &schedule, level as usize, &mut prng);
        }
        if (level - 1) % every == 0 {
            let at = (level - 1) as usize;
            t.set("noise level", level - 1);
            t.set("signal left", schedule.signal[at]);
            show(&mut sampling, &samples, &drawn);
            chart.add("sampling", level - 1, distance_to_data(&drawn, &data, schedule.signal[at]));
        }
    }
    let off = distance_to_data(&drawn, &data, 1.0);
    t.set("distance to the data", off);
    if off < 0.01 {
        t.note("Every sample has landed on the shape, at or right beside a data point: the exact score of a small data set can only give that data back");
    } else {
        t.note("The steps were too coarse: the samples stop short of the shape, between the data points");
    }
}
