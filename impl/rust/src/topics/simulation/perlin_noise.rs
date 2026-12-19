//! Perlin noise: smooth random-looking values from random gradients fixed at the points of a lattice.
//!
//! Each lattice point gets a random gradient: a slope in one dimension, a unit vector in two. The
//! noise at a point between lattice points blends what the gradients of the surrounding lattice
//! points predict for it, weighting them with the fade curve 6u^5 - 15u^4 + 10u^3, which is flat at
//! both ends so that the pieces join without kinks. The noise is 0 at every lattice point. Adding
//! octaves, copies at double the frequency and half the amplitude, gives finer detail.

use std::f64::consts::TAU;

use algoviz::prelude::*;

type Gradient = (f64, f64);
type Lattice = Vec<Vec<Gradient>>;

/// 6u^5 - 15u^4 + 10u^3: 0 at 0 and 1 at 1, with zero slope and curvature at both ends.
fn fade(u: f64) -> f64 {
    u * u * u * (u * (u * 6.0 - 15.0) + 10.0)
}

/// Noise at x, from 0 to the number of cells: blend the lines through the two nearest lattice points.
fn noise_1d(gradients: &[f64], x: f64, smooth: bool) -> f64 {
    let i = (x as i64).min(gradients.len() as i64 - 2) as usize;
    let u = x - i as f64;
    let left = gradients[i] * u; // what the gradient at i predicts for x
    let right = gradients[i + 1] * (u - 1.0); // what the gradient at i + 1 predicts
    let weight = if smooth { fade(u) } else { u };
    left + weight * (right - left)
}

/// Noise at (x, y): each corner of the cell contributes its gradient's dot product with the offset to the point.
fn noise_2d(gradients: &Lattice, x: f64, y: f64) -> f64 {
    let cells = gradients.len() as i64 - 1;
    let i = (x as i64).min(cells - 1) as usize;
    let j = (y as i64).min(cells - 1) as usize;
    let u = x - i as f64;
    let v = y - j as f64;
    let (gx, gy) = gradients[j][i];
    let corner00 = gx * u + gy * v;
    let (gx, gy) = gradients[j][i + 1];
    let corner10 = gx * (u - 1.0) + gy * v;
    let (gx, gy) = gradients[j + 1][i];
    let corner01 = gx * u + gy * (v - 1.0);
    let (gx, gy) = gradients[j + 1][i + 1];
    let corner11 = gx * (u - 1.0) + gy * (v - 1.0);
    let fu = fade(u);
    let fv = fade(v);
    let bottom = corner00 + fu * (corner10 - corner00);
    let top = corner01 + fu * (corner11 - corner01);
    bottom + fv * (top - bottom)
}

/// Sample the sum of the octaves `samples` times per cell. Octave k has 2^k times as many cells and half the
/// amplitude of octave k - 1. Returns the samples.
fn perlin_1d(
    plane: &TracedPlane,
    chart: Option<&TracedPlot>,
    octaves: &[Vec<f64>],
    samples: usize,
    smooth: bool,
) -> Vec<f64> {
    let gradients = &octaves[0];
    let cells = gradients.len() - 1;
    for (i, &g) in gradients.iter().enumerate() {
        let i = i as f64;
        plane.path(&format!("gradient {i}"), &[(i - 0.25, -0.25 * g), (i + 0.25, 0.25 * g)], false, "visited");
    }
    let mut values = Vec::new();
    for s in 0..=cells * samples {
        let x = s as f64 / samples as f64;
        if s % samples == 0 && s < cells * samples {
            let i = s / samples; // a new cell: show the two lines the noise blends across it
            let fi = i as f64;
            plane.path("left line", &[(fi, 0.0), (fi + 1.0, gradients[i])], false, "frontier");
            plane.path("right line", &[(fi, -gradients[i + 1]), (fi + 1.0, 0.0)], false, "pivot");
        }
        let mut total = 0.0;
        let mut amplitude = 1.0;
        let mut frequency = 1.0;
        for (k, octave) in octaves.iter().enumerate() {
            let value = amplitude * noise_1d(octave, x * frequency, smooth);
            if let Some(chart) = chart {
                chart.add(&format!("octave {}", k + 1), x, value);
            }
            total += value;
            amplitude *= 0.5;
            frequency *= 2.0;
        }
        plane.extend("noise", x, total);
        values.push(total);
    }
    plane.path("left line", &[], false, None);
    plane.path("right line", &[], false, None);
    values
}

/// Fill the table with the noise at the centres of `samples` by `samples` squares in every cell, then colour the
/// whole plane.
fn perlin_2d(plane: &mut TracedPlane, table: &mut TracedGrid, gradients: &Lattice, samples: usize) {
    let cells = gradients.len() - 1;
    for j in 0..=cells {
        for i in 0..=cells {
            let (gx, gy) = gradients[j][i];
            plane.add(i, j);
            let (x, y) = (i as f64, j as f64);
            plane.path(&format!("gradient {i},{j}"), &[(x, y), (x + 0.4 * gx, y + 0.4 * gy)], false, "visited");
        }
    }
    let n = cells * samples;
    let probe = plane.add_with(0.0, 0.0, "sample", "diamond");
    for r in 0..n {
        // the table's top row is the top of the plane
        let y = (2 * (n - 1 - r) + 1) as f64 / (2 * samples) as f64;
        for c in 0..n {
            let x = (2 * c + 1) as f64 / (2 * samples) as f64;
            plane.move_to(probe, x, y);
            table.set_real(r, c, noise_2d(gradients, x, y));
        }
    }
    plane.remove(probe);
    plane.set_field(4 * cells + 1, 4 * cells + 1, |x, y| noise_2d(gradients, x, y), false);
}

/// k / samples written out, 5 / 2 as "2.5" and 4 / 2 as "2". `samples` must divide 100.
fn label(k: usize, samples: usize) -> String {
    let whole = k / samples;
    let hundredths = k % samples * 100 / samples;
    if hundredths == 0 {
        return whole.to_string();
    }
    let mut text = format!("{}.{}{}", whole, hundredths / 10, hundredths % 10);
    while text.ends_with('0') {
        text.pop();
    }
    text
}

pub fn run(input: &Json, t: &Tracer) {
    t.legend("visited", "Gradient");
    t.legend("frontier", "Line of the left gradient");
    t.legend("pivot", "Line of the right gradient");
    let mut prng = Prng::new(input["seed"].as_i64() as u64);
    let cells = input["cells"].as_usize();
    let samples = input["samples"].as_usize();
    if input["dimensions"].as_i64() == 1 {
        let plane = t.plane(
            "noise",
            &Json::object(vec![
                ("x_min", Json::from(0)),
                ("x_max", Json::from(cells)),
                ("y_min", Json::from(-1)),
                ("y_max", Json::from(1)),
                ("x_label", Json::from("x")),
                ("y_label", Json::from("noise")),
            ]),
        );
        let count = input["octaves"].as_usize();
        let mut octaves = Vec::new();
        for k in 0..count {
            let mut gradients = Vec::new();
            for _ in 0..(cells << k) + 1 {
                gradients.push(2.0 * prng.next_double() - 1.0);
            }
            octaves.push(gradients);
        }
        let mut chart = None;
        if count > 1 {
            let mut series = Vec::new();
            for k in 0..count {
                series.push(format!("octave {}", k + 1));
            }
            chart = Some(t.plot("octaves", &series, "x", "noise"));
        }
        perlin_1d(&plane, chart.as_ref(), &octaves, samples, input["smooth"].as_bool());
    } else {
        let mut plane = t.plane(
            "noise",
            &Json::object(vec![
                ("x_min", Json::from(0)),
                ("x_max", Json::from(cells)),
                ("y_min", Json::from(0)),
                ("y_max", Json::from(cells)),
            ]),
        );
        let mut gradients: Lattice = vec![Vec::new(); cells + 1];
        for row in gradients.iter_mut() {
            for _ in 0..=cells {
                let angle = TAU * prng.next_double();
                row.push((fmath::cos(angle), fmath::sin(angle)));
            }
        }
        let n = cells * samples;
        let mut rows = Vec::new();
        let mut cols = Vec::new();
        for r in 0..n {
            rows.push(label(2 * (n - 1 - r) + 1, 2 * samples));
        }
        for c in 0..n {
            cols.push(label(2 * c + 1, 2 * samples));
        }
        let mut table = t.table("samples", &rows, &cols);
        perlin_2d(&mut plane, &mut table, &gradients, samples);
    }
}
