//! Calibration: does a classifier that says "90% sure" turn out right 90% of the time?
//!
//! The predictions are sorted into bins by confidence, and each bin's mean confidence is compared with the
//! share of its predictions that were right: the reliability diagram. The expected calibration error (ECE)
//! is the average gap. Temperature scaling then divides every score by one number T, chosen to minimise the
//! negative log-likelihood, and the diagram is drawn again. The predictions are made up by a stated rule.

use algoviz::prelude::*;

const GOLDEN: f64 = 0.6180339887498949; // (sqrt(5) - 1) / 2

struct Predictions {
    scores: Vec<f64>,
    right: Vec<bool>,
}

/// The stand-in classifier. Each prediction has a true margin m: it is right with probability sigmoid(m).
/// What the classifier reports is a distorted score: m times a factor ("scale"), or m * m / pivot ("twist"),
/// which is too small below the pivot and too large above it.
fn make_predictions(prng: &mut Prng, count: i64, max_margin: f64, rule: &Json) -> Predictions {
    let mut made = Predictions { scores: Vec::new(), right: Vec::new() };
    let scale = rule["kind"].as_str() == "scale";
    for _ in 0..count {
        let margin = max_margin * prng.next_double();
        let chance = prng.next_double();
        made.right.push(chance < fmath::sigmoid(margin));
        if scale {
            made.scores.push(margin * rule["factor"].as_f64());
        } else {
            made.scores.push(margin * margin / rule["pivot"].as_f64());
        }
    }
    made
}

/// log(sigmoid(x)), arranged so that neither tail overflows.
fn log_sigmoid(x: f64) -> f64 {
    if x >= 0.0 {
        return -fmath::log(1.0 + fmath::exp(-x));
    }
    x - fmath::log(1.0 + fmath::exp(x))
}

/// The mean of -log(probability given to what actually happened), with every score divided by T.
fn negative_log_likelihood(made: &Predictions, temperature: f64) -> f64 {
    let mut total = 0.0;
    for k in 0..made.scores.len() {
        let scaled = made.scores[k] / temperature;
        total -= if made.right[k] { log_sigmoid(scaled) } else { log_sigmoid(-scaled) };
    }
    total / made.scores.len() as f64
}

/// Predictions grouped by confidence, in equal slices of the range from 0.5 to 1.
struct Bins {
    count: Vec<i64>,
    confidence: Vec<f64>, // the sum of the confidences in the bin
    right: Vec<i64>,
    total: i64,
}

impl Bins {
    fn new(made: &Predictions, temperature: f64, bins: i64) -> Bins {
        let size = bins as usize;
        let mut result = Bins {
            count: vec![0; size],
            confidence: vec![0.0; size],
            right: vec![0; size],
            total: made.scores.len() as i64,
        };
        for k in 0..made.scores.len() {
            let c = fmath::sigmoid(made.scores[k] / temperature);
            let b = (bins - 1).min(((c - 0.5) * 2.0 * bins as f64) as i64) as usize;
            result.count[b] += 1;
            result.confidence[b] += c;
            if made.right[k] {
                result.right[b] += 1;
            }
        }
        result
    }

    fn mean_confidence(&self, b: usize) -> f64 {
        self.confidence[b] / self.count[b] as f64
    }

    fn accuracy(&self, b: usize) -> f64 {
        self.right[b] as f64 / self.count[b] as f64
    }

    /// The gap between confidence and accuracy in each bin, weighted by the share of predictions in it.
    fn expected_calibration_error(&self) -> f64 {
        let mut sum = 0.0;
        for b in 0..self.count.len() {
            if self.count[b] > 0 {
                let gap = self.accuracy(b) - self.mean_confidence(b);
                sum += self.count[b] as f64 * (if gap >= 0.0 { gap } else { -gap });
            }
        }
        sum / self.total as f64
    }
}

/// A share between 0 and 1 as a whole percentage.
fn percent(x: f64) -> i64 {
    (x * 100.0 + 0.5) as i64
}

/// Fill the table and draw one point per bin on the reliability diagram, joined by a line.
fn show(bins: &Bins, table: &mut TracedGrid, diagram: &mut TracedPlane, name: &str, state: &str) -> Vec<usize> {
    let mut points = Vec::new();
    let mut line = Vec::new();
    for b in 0..bins.count.len() {
        table.set(b, 0, bins.count[b]);
        if bins.count[b] == 0 {
            for column in 1..4 {
                table.set_text(b, column, "-");
            }
            continue;
        }
        let confidence = bins.mean_confidence(b);
        let accuracy = bins.accuracy(b);
        table.set(b, 1, percent(confidence));
        table.set(b, 2, percent(accuracy));
        table.set(b, 3, percent(accuracy) - percent(confidence));
        points.push(diagram.add_with(confidence, accuracy, None, "diamond"));
        line.push((confidence, accuracy));
    }
    diagram.path(name, &line, false, state);
    points
}

/// Scan a grid of temperatures for the lowest loss, then close in on the minimum by golden-section search.
/// The loss is convex in 1 / T, so it has a single valley in T and narrowing a bracket around it is safe.
fn fit_temperature(made: &Predictions, low: f64, high: f64, steps: i64, chart: &TracedPlot) -> f64 {
    let width = (high - low) / (steps - 1) as f64;
    let mut best = low;
    let mut best_loss = 0.0;
    for k in 0..steps {
        let temperature = low + width * k as f64;
        let loss = negative_log_likelihood(made, temperature);
        chart.add("loss", temperature, loss);
        if k == 0 || loss < best_loss {
            best = temperature;
            best_loss = loss;
        }
    }
    let mut a = low.max(best - width);
    let mut b = high.min(best + width);
    let mut left = b - GOLDEN * (b - a);
    let mut right_side = a + GOLDEN * (b - a);
    let mut left_loss = negative_log_likelihood(made, left);
    let mut right_loss = negative_log_likelihood(made, right_side);
    while b - a > 1e-4 {
        if left_loss < right_loss {
            b = right_side;
            right_side = left;
            right_loss = left_loss;
            left = b - GOLDEN * (b - a);
            left_loss = negative_log_likelihood(made, left);
        } else {
            a = left;
            left = right_side;
            left_loss = right_loss;
            right_side = a + GOLDEN * (b - a);
            right_loss = negative_log_likelihood(made, right_side);
        }
    }
    (a + b) / 2.0
}

pub fn run(input: &Json, t: &Tracer) {
    let mut prng = Prng::new(input["seed"].as_u64());
    let made = make_predictions(&mut prng, input["count"].as_i64(), input["max_margin"].as_f64(), &input["rule"]);
    let count = input["bins"].as_i64();
    let labels: Vec<String> =
        (0..count).map(|b| format!("{}-{}%", 50 + 50 * b / count, 50 + 50 * (b + 1) / count)).collect();
    t.legend("target", "Before scaling");
    t.legend("done", "After scaling");

    let mut diagram = t.plane("reliability", &input["plane"]);
    diagram.path("perfect calibration", &[(0.5, 0.5), (1.0, 1.0)], false, None);
    let mut table = t.table("bins", &labels, &["count", "confidence %", "accuracy %", "gap"]);
    let before = Bins::new(&made, 1.0, count);
    let points = show(&before, &mut table, &mut diagram, "before", "target");
    let error_before = before.expected_calibration_error();
    t.set("ECE before", error_before);
    t.set("loss before", negative_log_likelihood(&made, 1.0));

    let chart = t.plot("loss", &["loss"], "temperature", "negative log-likelihood");
    let search = &input["search"];
    let temperature =
        fit_temperature(&made, search["low"].as_f64(), search["high"].as_f64(), search["steps"].as_i64(), &chart);
    t.set("temperature", temperature);
    t.set("loss after", negative_log_likelihood(&made, temperature));
    if temperature > 0.95 && temperature < 1.05 {
        t.note("The best temperature is almost exactly 1: dividing by it changes almost nothing");
    } else if temperature > 1.0 {
        t.note("The best temperature is above 1: dividing by it pulls every confidence towards 50%");
    } else {
        t.note("The best temperature is below 1: dividing by it pushes every confidence away from 50%");
    }

    diagram.remove_all(&points);
    let after = Bins::new(&made, temperature, count);
    show(&after, &mut table, &mut diagram, "after", "done");
    let error_after = after.expected_calibration_error();
    t.set("ECE after", error_after);
    if error_before < 0.03 {
        t.note(
            "The classifier was already calibrated: every bin was within a few points of the diagonal, and still is",
        );
    } else if error_after < error_before / 2.0 {
        t.note("One number was enough: the bins now lie along the diagonal, and no prediction changed its answer");
    } else {
        t.note("One temperature cannot fix this: it moves every confidence the same way, and the errors here point both ways");
    }
}
