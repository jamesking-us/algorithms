//! The diamond-square algorithm: a random landscape on a (2^k + 1) by (2^k + 1) grid of heights, coarse to fine.
//!
//! Start with the four corners. Then, while the squares are bigger than one cell, halve them in two steps. The
//! diamond step sets the middle of every square to the average of its four corners plus a random offset. The square
//! step sets the middle of every edge to the average of the points above, right, below and left of it (three on the
//! border of the grid) plus a random offset. Every pass the offsets shrink by the roughness factor, so big hills come
//! first and small bumps last.

use algoviz::prelude::*;

const AROUND: [(i64, i64); 4] = [(-1, 0), (0, 1), (1, 0), (0, -1)]; // above, right, below, left

type Heights = Vec<Vec<f64>>;

/// A random number between -amplitude and amplitude.
fn offset(amplitude: f64, prng: &mut Prng) -> f64 {
    (2.0 * prng.next_double() - 1.0) * amplitude
}

/// The middle of every step-by-step square: the average of its corners plus an offset.
fn diamond_step(heights: &mut TracedGrid, h: &mut Heights, step: usize, amplitude: f64, prng: &mut Prng) {
    let n = h.len();
    let half = step / 2;
    for r in (half..n).step_by(step) {
        for c in (half..n).step_by(step) {
            let average =
                (h[r - half][c - half] + h[r - half][c + half] + h[r + half][c + half] + h[r + half][c - half]) / 4.0;
            h[r][c] = average + offset(amplitude, prng);
            heights.set_real(r, c, h[r][c]);
            heights.mark(r, c, "frontier");
        }
    }
}

/// The middle of every edge: the average of the points half a step away that exist, plus an offset.
fn square_step(heights: &mut TracedGrid, h: &mut Heights, step: usize, amplitude: f64, prng: &mut Prng) {
    let n = h.len();
    let half = step / 2;
    for r in (0..n).step_by(half) {
        for c in ((r + half) % step..n).step_by(step) {
            let mut total = 0.0;
            let mut count = 0;
            for (dr, dc) in AROUND {
                let nr = r as i64 + dr * half as i64;
                let nc = c as i64 + dc * half as i64;
                if nr >= 0 && nr < n as i64 && nc >= 0 && nc < n as i64 {
                    total += h[nr as usize][nc as usize];
                    count += 1;
                }
            }
            h[r][c] = total / count as f64 + offset(amplitude, prng);
            heights.set_real(r, c, h[r][c]);
        }
    }
}

/// Draw the heights known so far, every `step`th row and column, as a landscape. Row 0 of the grid is the far edge
/// of the plane.
fn show_landscape(plane: &TracedPlane, h: &Heights, step: usize) {
    let n = h.len();
    let points = (n - 1) / step + 1;
    plane.set_field(points, points, |x, y| h[n - 1 - y as usize][x as usize], true);
}

/// Fill in every height, pass by pass.
fn diamond_square(
    heights: &mut TracedGrid,
    plane: &TracedPlane,
    t: &Tracer,
    h: &mut Heights,
    mut amplitude: f64,
    roughness: f64,
    prng: &mut Prng,
) {
    let n = h.len();
    let mut step = n - 1;
    show_landscape(plane, h, step);
    while step > 1 {
        t.set("step", step);
        t.set("offsets up to", amplitude);
        diamond_step(heights, h, step, amplitude, prng);
        square_step(heights, h, step, amplitude, prng);
        step /= 2;
        amplitude *= roughness;
        show_landscape(plane, h, step);
    }
}

pub fn run(input: &Json, t: &Tracer) {
    t.legend("done", "Corner");
    t.legend("frontier", "Set by a diamond step");
    let n = input["size"].as_usize();
    let mut prng = Prng::new(input["seed"].as_i64() as u64);
    let mut labels = Vec::new();
    for k in 0..n {
        labels.push(k.to_string());
    }
    let mut heights = t.table("heights", &labels, &labels);
    let plane = t.plane(
        "landscape",
        &Json::object(vec![
            ("x_min", Json::from(0)),
            ("x_max", Json::from(n - 1)),
            ("y_min", Json::from(0)),
            ("y_max", Json::from(n - 1)),
        ]),
    );
    let mut h: Heights = vec![vec![0.0; n]; n];
    let corners = [(0, 0), (0, n - 1), (n - 1, n - 1), (n - 1, 0)];
    for (k, &(r, c)) in corners.iter().enumerate() {
        h[r][c] = input["corners"][k].as_f64();
        heights.set_real(r, c, h[r][c]);
        heights.mark(r, c, "done");
    }
    let roughness = input["roughness"].as_f64();
    t.set("roughness", roughness);
    diamond_square(&mut heights, &plane, t, &mut h, input["amplitude"].as_f64(), roughness, &mut prng);
}
