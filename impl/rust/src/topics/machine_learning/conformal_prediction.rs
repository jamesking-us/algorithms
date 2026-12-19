//! Split conformal prediction: turning a classifier's scores into sets of classes with a coverage promise.
//!
//! A calibration set the classifier has not seen gives one number per example: how far the classifier was from
//! being sure of the true class. A high quantile of those numbers becomes a threshold, and for a new example
//! every class that is not further off than the threshold goes into the prediction set. If the new examples
//! are like the calibration ones, the true class is in the set at least as often as was asked for.
//!
//! The classifier itself is a stand-in: its scores are generated, stronger for the true class, plus noise.

use algoviz::prelude::*;

type Vector = Vec<f64>;

const EVERYTHING: f64 = 2.0; // a threshold no score can exceed: every class is included

fn softmax(logits: &[f64]) -> Vector {
    let mut exps: Vector = logits.iter().map(|&v| fmath::exp(v)).collect();
    let mut total = 0.0;
    for &e in &exps {
        total += e;
    }
    for e in exps.iter_mut() {
        *e /= total;
    }
    exps
}

/// One example: its true class, and the probabilities the stand-in classifier gives to each class.
struct Example {
    label: usize,
    probabilities: Vector,
}

impl Example {
    fn new(prng: &mut Prng, classes: usize, strength: f64) -> Example {
        let label = prng.next_int(classes);
        let mut logits = Vec::new();
        for k in 0..classes {
            let noise = prng.next_gaussian();
            logits.push((if k == label { strength } else { 0.0 }) + noise);
        }
        Example { label, probabilities: softmax(&logits) }
    }

    /// The non-conformity score of class k: 1 minus its probability. Small means "fits well".
    fn score(&self, k: usize) -> f64 {
        1.0 - self.probabilities[k]
    }
}

/// A sorted copy, smallest first, by insertion sort.
fn in_order(scores: &[f64]) -> Vector {
    let mut ordered = scores.to_vec();
    for a in 1..ordered.len() {
        let mut b = a;
        while b > 0 && ordered[b] < ordered[b - 1] {
            ordered.swap(b, b - 1);
            b -= 1;
        }
    }
    ordered
}

/// Which of the sorted calibration scores to use: the ⌈(count + 1)·target/100⌉-th smallest.
///
/// The "+ 1" stands for the new example itself; without it the sets come out slightly too small.
fn rank_needed(count: i64, target: i64) -> i64 {
    ((count + 1) * target + 99) / 100
}

fn threshold_from(ordered: &[f64], rank: i64) -> f64 {
    if rank <= ordered.len() as i64 { ordered[rank as usize - 1] } else { EVERYTHING }
}

fn hundredths(x: f64) -> i64 {
    (x * 100.0 + 0.5) as i64
}

pub fn run(input: &Json, t: &Tracer) {
    let names = input["classes"].as_string_vec();
    let classes = names.len();
    let target = input["target"].as_i64();
    let count = input["calibration"].as_i64();
    let tests = input["test"].as_i64();
    let runs = input["runs"].as_i64();
    let shown = input["shown"].as_i64();
    let every = input["every"].as_i64();
    let strength = input["strength"].as_f64();
    let test_strength = input["test_strength"].as_f64();
    let shifted = test_strength != strength;
    let mut prng = Prng::new(input["seed"].as_u64());
    t.legend("active", "In the prediction set");
    t.legend("target", "True class left out");
    t.set("coverage asked for %", target);
    t.set("calibration points", count);

    let mut table: Option<TracedGrid> = None;
    let mut coverage: Option<TracedPlot> = None;
    let mut sizes: Option<TracedPlot> = None;
    let mut summary: Option<TracedGrid> = None;
    let mut lowest = tests; // the fewest and the most test sets that any one run covered
    let mut highest = 0;
    let mut covered_overall = 0;
    for attempt in 0..runs {
        // Calibrate: score every calibration example by its true class, and read off the threshold.
        let mut scores = Vec::new();
        for _ in 0..count {
            let example = Example::new(&mut prng, classes, strength);
            scores.push(example.score(example.label));
        }
        let ordered = in_order(&scores);
        let rank = rank_needed(count, target);
        let threshold = threshold_from(&ordered, rank);
        if attempt == 0 {
            let ranks = t.plot("calibration scores", &["sorted scores", "threshold"], "rank", "calibration score");
            for (k, &score) in ordered.iter().enumerate() {
                ranks.add("sorted scores", k + 1, score);
            }
            t.set("rank needed", rank);
            if rank <= count {
                ranks.add("threshold", 1, threshold);
                ranks.add("threshold", count, threshold);
                t.set("threshold", threshold);
                t.note(format!(
                    "The calibration scores in order: the threshold is score number {rank} of {count}, so {rank} of the {count} fall at or below it"
                ));
            } else {
                t.note(format!(
                    "{count} calibration points are too few for {target}%: the rank needed, {rank}, is past the end, so every class has to go into every set"
                ));
            }
            let mut columns = names.clone();
            columns.push("set size".to_string());
            table = Some(t.table("test points", NO_LABELS, &columns));
            let c = coverage.insert(t.plot("coverage", &["covered so far", "asked for"], "test points", "coverage %"));
            sizes = Some(t.plot("set size", &["average set size"], "test points", "classes per set"));
            c.add("asked for", 0, target);
            c.add("asked for", tests, target);
        }

        // Predict: a class goes into the set when its score is within the threshold.
        let mut covered = 0;
        let mut size_total = 0;
        for j in 0..tests {
            let example = Example::new(&mut prng, classes, test_strength);
            let mut size = 0;
            let mut holds_truth = false;
            let mut row = None;
            if attempt == 0 && j < shown {
                let grid = table.as_mut().unwrap();
                row = Some(grid.add_labelled_row(&format!("{} {}", j + 1, names[example.label])));
            }
            for k in 0..classes {
                let inside = example.score(k) <= threshold;
                if inside {
                    size += 1;
                    if k == example.label {
                        holds_truth = true;
                    }
                }
                if let Some(r) = row {
                    let grid = table.as_mut().unwrap();
                    grid.set(r, k, hundredths(example.probabilities[k]));
                    if inside {
                        grid.mark(r, k, "active");
                    } else if k == example.label {
                        grid.mark(r, k, "target");
                    }
                }
            }
            if let Some(r) = row {
                table.as_mut().unwrap().set(r, classes, size);
            }
            if holds_truth {
                covered += 1;
            }
            size_total += size;
            if attempt == 0 && ((j + 1) % every == 0 || j + 1 == tests) {
                coverage.as_ref().unwrap().add("covered so far", j + 1, covered as f64 * 100.0 / (j + 1) as f64);
                sizes.as_ref().unwrap().add("average set size", j + 1, size_total as f64 / (j + 1) as f64);
            }
        }

        if covered < lowest {
            lowest = covered;
        }
        if covered > highest {
            highest = covered;
        }
        covered_overall += covered;
        if attempt == 0 {
            t.set("coverage %", covered as f64 * 100.0 / tests as f64);
            t.set("average set size", size_total as f64 / tests as f64);
        }
        if runs > 1 {
            if attempt == 0 {
                summary = Some(t.table("runs", NO_LABELS, &["threshold", "coverage %", "average set size"]));
                t.note(format!(
                    "That was one calibration set. {} more runs follow, each with fresh calibration and test points",
                    runs - 1
                ));
            }
            let grid = summary.as_mut().unwrap();
            let line = grid.add_labelled_row(&format!("run {}", attempt + 1));
            if rank <= count {
                grid.set_real(line, 0, threshold);
            } else {
                grid.set_text(line, 0, "none");
            }
            grid.set_real(line, 1, covered as f64 * 100.0 / tests as f64);
            grid.set_real(line, 2, size_total as f64 / tests as f64);
            if covered * 100 < target * tests {
                grid.mark(line, 1, "target");
            }
        }
    }

    let total = tests * runs;
    let met = covered_overall * 100 >= target * total;
    let held = format!("{covered_overall} of the {total} test sets hold the true class");
    if runs > 1 {
        t.set("coverage over all runs %", covered_overall as f64 * 100.0 / total as f64);
        t.note(format!(
            "Between {lowest} and {highest} of each run's {tests} test sets hold the true class: with {count} calibration points the threshold is partly luck"
        ));
    }
    if met && runs > 1 {
        t.note(format!(
            "Over all the runs {held}; {target}% was asked for. The promise is about this average, not about any one run"
        ));
    } else if met {
        t.note(format!("{held}; {target}% was asked for"));
    } else if shifted {
        t.note(format!(
            "The test points are not like the calibration points, so the promise no longer applies: only {held}, short of {target}%"
        ));
    } else {
        t.note(format!(
            "{held}, below {target}%: the promise is an average over calibration sets, and a single test set can fall either side"
        ));
    }
}
