//! AdaBoost: train one-question classifiers in turn, each on the points the ones before it got wrong, and let them vote.

use algoviz::prelude::*;

const AXES: [&str; 2] = ["x", "y"];

type Line = Vec<(f64, f64)>;

/// Predicts `sign` (+1 or -1) where the coordinate on `axis` is below the threshold, and the opposite elsewhere.
#[derive(Clone, Copy)]
struct Stump {
    axis: usize,
    threshold: f64,
    sign: i64,
}

impl Stump {
    fn predict(&self, x: f64, y: f64) -> i64 {
        let value = if self.axis == 0 { x } else { y };
        if value < self.threshold { self.sign } else { -self.sign }
    }
}

/// The number to two decimal places without trailing zeros, written the same way in every language.
fn decimal(value: f64) -> String {
    let hundredths = (value.abs() * 100.0 + 0.5).floor() as i64;
    let mut text = (hundredths / 100).to_string();
    if hundredths % 100 != 0 {
        text += &format!(".{}", hundredths % 100 / 10);
        if hundredths % 10 != 0 {
            text += &(hundredths % 10).to_string();
        }
    }
    if value < 0.0 && hundredths > 0 { format!("-{text}") } else { text }
}

/// The stump as a rule, such as "x < 3.5 is +".
fn describe(stump: &Stump) -> String {
    format!("{} < {} is {}", AXES[stump.axis], decimal(stump.threshold), if stump.sign > 0 { "+" } else { "-" })
}

/// The stump with the smallest weighted error, and that error. None if every point is in the same place.
///
/// Thresholds lie halfway between neighbouring values on each axis; each is tried both ways
/// round. Of equally good stumps the first one tried wins.
fn best_stump(xs: &[f64], ys: &[f64], labels: &[i64], weights: &[f64]) -> (Option<Stump>, f64) {
    let mut best: Option<Stump> = None;
    let mut best_error = 0.0;
    for axis in 0..2 {
        let mut values = if axis == 0 { xs.to_vec() } else { ys.to_vec() };
        values.sort_by(|a, b| a.partial_cmp(b).unwrap());
        values.dedup();
        for k in 0..values.len().saturating_sub(1) {
            let threshold = (values[k] + values[k + 1]) / 2.0;
            for sign in [1, -1] {
                let stump = Stump { axis, threshold, sign };
                let mut error = 0.0;
                for i in 0..xs.len() {
                    if stump.predict(xs[i], ys[i]) != labels[i] {
                        error += weights[i];
                    }
                }
                if best.is_none() || error < best_error {
                    best = Some(stump);
                    best_error = error;
                }
            }
        }
    }
    (best, best_error)
}

/// The weighted vote at a position: positive means class +, negative class -.
fn score(stumps: &[Stump], alphas: &[f64], x: f64, y: f64) -> f64 {
    let mut total = 0.0;
    for k in 0..stumps.len() {
        total += alphas[k] * stumps[k].predict(x, y) as f64;
    }
    total
}

fn boundary(plane: &TracedPlane, stump: &Stump) -> Line {
    if stump.axis == 0 {
        return vec![(stump.threshold, plane.y_min()), (stump.threshold, plane.y_max())];
    }
    vec![(plane.x_min(), stump.threshold), (plane.x_max(), stump.threshold)]
}

#[derive(Default)]
struct Ensemble {
    stumps: Vec<Stump>,
    alphas: Vec<f64>,
}

/// Boost stumps for up to `rounds` rounds. Return the stumps and their votes.
fn adaboost(
    plane: &TracedPlane,
    table: &mut TracedGrid,
    chart: &TracedPlot,
    t: &Tracer,
    points: &[usize],
    labels: &[i64],
    rounds: i64,
) -> Ensemble {
    let n = points.len();
    let mut xs = Vec::new();
    let mut ys = Vec::new();
    for &p in points {
        xs.push(plane.x(p));
        ys.push(plane.y(p));
    }
    let mut weights = vec![1.0 / n as f64; n];
    for i in 0..n {
        table.set_real(0, i, weights[i]);
    }
    let mut ensemble = Ensemble::default();
    for round in 1..=rounds {
        t.set("round", round);
        let (found, error) = best_stump(&xs, &ys, labels, &weights);
        let Some(stump) = found else {
            t.note("Every point is in the same place, so no stump can split them");
            break;
        };
        t.set("weighted error", error);
        if error >= 0.5 {
            t.note("No stump does better than a coin toss on these weights, so boosting stops");
            break;
        }
        // The stump's say in the vote: large when its weighted error is small.
        let alpha = 0.5 * fmath::log((1.0 - error) / if error < 1e-10 { 1e-10 } else { error });
        t.set("alpha", alpha);
        ensemble.stumps.push(stump);
        ensemble.alphas.push(alpha);
        plane.path(&format!("round {round}: {}", describe(&stump)), &boundary(plane, &stump), false, None);

        // Reweight: mistakes are multiplied by e^alpha, hits by e^-alpha, then all are scaled to sum to one.
        let mut wrong = Vec::new();
        let mut right = Vec::new();
        let mut total = 0.0;
        for i in 0..n {
            let vote = stump.predict(xs[i], ys[i]);
            if vote != labels[i] {
                wrong.push(points[i]);
            } else {
                right.push(points[i]);
            }
            weights[i] *= fmath::exp(-alpha * labels[i] as f64 * vote as f64);
            total += weights[i];
        }
        for i in 0..n {
            weights[i] /= total;
            table.set_real(0, i, weights[i]);
        }
        plane.mark_all(&right, "idle");
        plane.mark_all(&wrong, "target");

        plane.set_field(21, 21, |x, y| score(&ensemble.stumps, &ensemble.alphas, x, y), false);
        let mut mistakes = 0;
        for i in 0..n {
            if (if score(&ensemble.stumps, &ensemble.alphas, xs[i], ys[i]) > 0.0 { 1 } else { -1 }) != labels[i] {
                mistakes += 1;
            }
        }
        chart.add("weighted error", round, error);
        chart.add("vote's error", round, mistakes as f64 / n as f64);
        if error == 0.0 {
            t.note("This stump alone classifies every point correctly, so there is nothing left to boost");
            break;
        }
    }
    ensemble
}

pub fn run(input: &Json, t: &Tracer) {
    t.legend("target", "Misclassified");
    let mut plane = t.plane("data", &input["plane"]);
    let mut points = Vec::new();
    let mut labels = Vec::new();
    for item in input["points"].as_array() {
        let label = item[2].as_i64();
        let point = plane.add_with(item[0].as_f64(), item[1].as_f64(), (points.len() + 1).to_string().as_str(), "dot");
        plane.group(point, label);
        points.push(point);
        labels.push(if label == 1 { 1 } else { -1 });
    }
    let names: Vec<String> = (0..points.len()).map(|i| (i + 1).to_string()).collect();
    let mut table = t.table("weights", &["weight"], &names);
    let chart = t.plot("error", &["weighted error", "vote's error"], "round", "error");
    let ensemble = adaboost(&plane, &mut table, &chart, t, &points, &labels, input["rounds"].as_i64());

    // The final classifier is the weighted vote; show which points it still gets wrong.
    let mut wrong = Vec::new();
    for i in 0..points.len() {
        let vote = score(&ensemble.stumps, &ensemble.alphas, plane.x(points[i]), plane.y(points[i]));
        if (if vote > 0.0 { 1 } else { -1 }) != labels[i] {
            wrong.push(points[i]);
        }
    }
    plane.mark_all(&points, "idle");
    plane.mark_all(&wrong, "target");
    t.set("vote's mistakes", wrong.len());
}
