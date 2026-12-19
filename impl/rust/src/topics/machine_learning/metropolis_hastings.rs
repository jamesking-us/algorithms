//! Metropolis-Hastings: draw samples from a distribution known only up to a constant, by a random walk that accepts or rejects each step.
//!
//! From the current point x, propose a point x' a random step away. If the target density is higher there,
//! move. If it is lower, move only with probability density(x') / density(x), and otherwise stay at x and count
//! x again. The constant that would make the density integrate to 1 cancels in that ratio, so it is never
//! needed. In the long run the walk spends time in each region in proportion to the density there, so a
//! histogram of the points it visits takes the target's shape.

use algoviz::prelude::*;

struct Bump {
    centre: f64,
    width: f64,
    height: f64,
}

/// The target, up to a constant: a sum of bell curves, each given as [centre, width, height].
fn density(bumps: &[Bump], x: f64) -> f64 {
    let mut total = 0.0;
    for bump in bumps {
        let d = (x - bump.centre) / bump.width;
        total += bump.height * fmath::exp(-0.5 * d * d);
    }
    total
}

/// The histogram bar that x falls in, or None if it is off the chart.
fn bin_of(plane: &TracedPlane, bins: usize, x: f64) -> Option<usize> {
    if x < plane.x_min() || x >= plane.x_max() {
        return None;
    }
    Some((((x - plane.x_min()) / (plane.x_max() - plane.x_min()) * bins as f64) as usize).min(bins - 1))
}

/// What the chain is drawn on.
struct Views<'a> {
    plane: &'a mut TracedPlane,
    histogram: &'a mut TracedArray,
    chart: &'a TracedPlot,
}

/// Run the chain for `steps` steps. The first `shown` are drawn one by one, then a summary every `every` steps.
#[allow(clippy::too_many_arguments)]
fn sample(
    bumps: &[Bump],
    views: Views,
    t: &Tracer,
    start: f64,
    step_size: f64,
    steps: i64,
    shown: i64,
    every: i64,
    prng: &mut Prng,
) {
    let Views { plane, histogram, chart } = views;
    let bins = histogram.size();
    let mut counts = vec![0i64; bins];
    let mut x = start;
    let mut p = density(bumps, x);
    let current = plane.add_with(x, p, "x", "diamond");
    let proposal = plane.add_with(x, p, "proposal", "dot");
    let mut flagged = false; // whether the proposal is drawn as rejected
    let mut accepted = 0;
    for k in 1..=steps {
        // Propose: a random step from a bell curve centred on x, as likely in one direction as the other.
        let candidate = x + prng.next_gaussian() * step_size;
        let q = density(bumps, candidate);
        if flagged {
            plane.mark(proposal, "idle");
            flagged = false;
        }
        plane.move_to(proposal, candidate, q);
        // Accept if q >= p, and otherwise with probability q / p: written u * p < q, it needs no division.
        let u = prng.next_double();
        if u * p < q {
            x = candidate;
            p = q;
            accepted += 1;
            plane.move_to(current, x, p);
        } else {
            plane.mark(proposal, "rejected");
            flagged = true;
        }
        // Either way the chain is now at x, and x is counted once more.
        if let Some(b) = bin_of(plane, bins, x) {
            counts[b] += 1;
            if k <= shown {
                histogram.set(b, counts[b]);
            }
        }
        if k == shown {
            plane.remove(proposal);
            t.note("From here on the chain runs unseen; the histogram is redrawn every few steps");
        }
        if k >= shown && (k % every == 0 || k == shown || k == steps) {
            t.resume();
            for i in 0..bins {
                if histogram.peek(i) != counts[i] {
                    histogram.set(i, counts[i]);
                }
            }
            if k > shown {
                plane.move_to(current, x, p);
            }
            t.set("step", k);
            t.set("accepted %", accepted * 100 / k);
            chart.add("acceptance", k, accepted as f64 / k as f64);
        }
        if k >= shown {
            t.pause(); // the chain goes on, but its steps are no longer recorded
        }
    }
    t.resume();
}

pub fn run(input: &Json, t: &Tracer) {
    t.legend("rejected", "Rejected proposal");
    let mut plane = t.plane("target", &input["plane"]);
    let bumps: Vec<Bump> = input["bumps"]
        .as_array()
        .iter()
        .map(|bump| Bump { centre: bump[0].as_f64(), width: bump[1].as_f64(), height: bump[2].as_f64() })
        .collect();
    // Draw the target density as a curve.
    let mut curve = Vec::new();
    for i in 0..61 {
        let x = plane.x_min() + (plane.x_max() - plane.x_min()) * i as f64 / 60.0;
        curve.push((x, density(&bumps, x)));
    }
    plane.path("density", &curve, false, None);
    let mut histogram = t.array("histogram", vec![0; input["bins"].as_usize()]);
    let chart = t.plot("acceptance", &["acceptance"], "step", "fraction accepted");
    let mut prng = Prng::new(input["seed"].as_u64());
    sample(
        &bumps,
        Views { plane: &mut plane, histogram: &mut histogram, chart: &chart },
        t,
        input["start"].as_f64(),
        input["step_size"].as_f64(),
        input["steps"].as_i64(),
        input["shown"].as_i64(),
        input["every"].as_i64(),
        &mut prng,
    );
}
