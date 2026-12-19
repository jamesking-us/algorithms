//! Self-organising map: a chain of units on the plane, each pulled towards the samples it wins and dragging its neighbours along.
//!
//! The units are numbered along the chain. For each sample, the unit closest to it (the winner, or best
//! matching unit) moves part of the way towards it, and so do the units near the winner along the chain,
//! by less the further along they are. The neighbourhood and the step size both shrink as training goes on:
//! first the chain as a whole unfolds over the data, then each unit settles on its own patch.

use algoviz::prelude::*;

/// The index of the unit closest to the sample; the earliest one if several are equally close.
fn winner(plane: &TracedPlane, units: &[usize], sample: usize) -> i64 {
    let mut best = 0;
    let mut best_distance = 0.0;
    for (u, &unit) in units.iter().enumerate() {
        let dx = plane.x(unit) - plane.x(sample);
        let dy = plane.y(unit) - plane.y(sample);
        let distance = dx * dx + dy * dy; // squared: the order is the same and no square root is needed
        if u == 0 || distance < best_distance {
            best = u as i64;
            best_distance = distance;
        }
    }
    best
}

fn chain(plane: &TracedPlane, units: &[usize]) -> Vec<(f64, f64)> {
    units.iter().map(|&unit| (plane.x(unit), plane.y(unit))).collect()
}

/// Present `steps` random samples. Rate and neighbourhood width go from their first value to their second.
#[allow(clippy::too_many_arguments)]
fn train(
    plane: &mut TracedPlane,
    t: &Tracer,
    units: &[usize],
    samples: &[usize],
    steps: i64,
    rate: [f64; 2],
    width: [f64; 2],
    prng: &mut Prng,
) {
    let count = units.len() as i64;
    let mut reach = -1;
    for step in 0..steps {
        let progress = step as f64 / steps as f64;
        let learning_rate = rate[0] + (rate[1] - rate[0]) * progress;
        let sigma = width[0] + (width[1] - width[0]) * progress;
        // Units more than two widths along the chain from the winner are left alone.
        let mut limit: i64 = 0;
        while (((limit + 1) * (limit + 1)) as f64) <= 4.0 * sigma * sigma && limit + 1 < count {
            limit += 1;
        }
        if limit != reach {
            reach = limit;
            t.set("neighbourhood", reach);
        }

        let sample = samples[prng.next_int(samples.len())];
        let best = winner(plane, units, sample);
        plane.pair(sample, units[best as usize]);
        for u in 0.max(best - reach)..count.min(best + reach + 1) {
            let d = u - best;
            let pull = learning_rate * fmath::exp((-(d * d)) as f64 / (2.0 * sigma * sigma));
            let unit = units[u as usize];
            let x = plane.x(unit);
            let y = plane.y(unit);
            let (sx, sy) = (plane.x(sample), plane.y(sample));
            plane.move_to(unit, x + pull * (sx - x), y + pull * (sy - y));
        }
        plane.path("chain", &chain(plane, units), false, None);
    }
}

pub fn run(input: &Json, t: &Tracer) {
    let mut plane = t.plane("data", &input["plane"]);
    let mut samples = Vec::new();
    for sample in input["samples"].as_array() {
        samples.push(plane.add(sample[0].as_f64(), sample[1].as_f64()));
    }
    let mut prng = Prng::new(input["seed"].as_u64());

    // The units start in a small random cluster in the middle of the plane.
    let centre_x = (plane.x_min() + plane.x_max()) / 2.0;
    let centre_y = (plane.y_min() + plane.y_max()) / 2.0;
    let spread = (plane.x_max() - plane.x_min()) / 10.0;
    let mut units = Vec::new();
    for u in 0..input["units"].as_i64() {
        let x = centre_x + (prng.next_double() - 0.5) * spread;
        let y = centre_y + (prng.next_double() - 0.5) * spread;
        let unit = plane.add_with(x, y, format!("{}", u + 1).as_str(), "diamond");
        plane.group(unit, 0);
        units.push(unit);
    }
    plane.path("chain", &chain(&plane, &units), false, None);
    let rate = [input["rate"][0].as_f64(), input["rate"][1].as_f64()];
    let width = [input["width"][0].as_f64(), input["width"][1].as_f64()];
    train(&mut plane, t, &units, &samples, input["steps"].as_i64(), rate, width, &mut prng);
}
