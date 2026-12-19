//! ROC curves, AUC and precision-recall: how good is a classifier's score at putting positives above negatives?
//!
//! Every example has a score and a true class. A threshold turns scores into answers: at or above it, "positive".
//! Lowering the threshold from the top score to the bottom one lets the examples in one at a time, and each step
//! moves the true positive rate (the share of positives let in) or the false positive rate (the share of negatives
//! let in). The ROC curve plots one against the other; the area under it (AUC) is computed by the trapezoid rule and
//! checked against its other meaning: the share of positive-negative pairs that the scores put in the right order.

use algoviz::prelude::*;

/// Scores from 0 to 100, scattered around a mean, rounded to a multiple of `step`. A stand-in classifier.
fn make_scores(prng: &mut Prng, count: i64, mean: f64, spread: f64, step: i64) -> Vec<i64> {
    let mut scores = Vec::new();
    for _ in 0..count {
        let mut value = mean + spread * prng.next_gaussian();
        value = value.clamp(0.0, 100.0);
        let whole = (value + 0.5) as i64;
        scores.push((whole + step / 2) / step * step);
    }
    scores
}

/// The examples from the highest score to the lowest; on a tie positives first, then by number.
fn ranked(scores: &[i64], positive: &[bool]) -> Vec<usize> {
    let mut order: Vec<usize> = (0..scores.len()).collect();
    order.sort_by(|&a, &b| scores[b].cmp(&scores[a]).then(positive[b].cmp(&positive[a])).then(a.cmp(&b)));
    order
}

/// The other meaning of AUC: the share of (positive, negative) pairs where the positive scores higher, a tie
/// counting one half. Every pair is compared.
fn pair_auc(scores: &[i64], positive: &[bool]) -> f64 {
    let mut halves: i64 = 0;
    let mut pairs: i64 = 0;
    for p in 0..scores.len() {
        if !positive[p] {
            continue;
        }
        for n in 0..scores.len() {
            if positive[n] {
                continue;
            }
            pairs += 1;
            if scores[p] > scores[n] {
                halves += 2;
            } else if scores[p] == scores[n] {
                halves += 1;
            }
        }
    }
    halves as f64 / (2.0 * pairs as f64)
}

pub fn run(input: &Json, t: &Tracer) {
    let mut prng = Prng::new(input["seed"].as_u64());
    let step = input["step"].as_i64();
    let total_positive = input["positives"].as_i64();
    let total_negative = input["negatives"].as_i64();
    let mut scores =
        make_scores(&mut prng, total_positive, input["positive_mean"].as_f64(), input["spread"].as_f64(), step);
    let negatives =
        make_scores(&mut prng, total_negative, input["negative_mean"].as_f64(), input["spread"].as_f64(), step);
    scores.extend(negatives);
    let positive: Vec<bool> = (0..scores.len()).map(|k| (k as i64) < total_positive).collect();
    t.legend("done", "True positive (let in)");
    t.legend("rejected", "False positive (let in)");

    let order = ranked(&scores, &positive);
    let values: Vec<i64> = order.iter().map(|&k| scores[k]).collect();
    let labels: Vec<&str> = order.iter().map(|&k| if positive[k] { "+" } else { "-" }).collect();
    let bars = t.labelled_array("scores", values, &labels);
    let roc = t.plane("ROC curve", &input["plane"]);
    roc.path("chance", &[(0.0, 0.0), (1.0, 1.0)], false, "visited");
    roc.path("ROC", &[(0.0, 0.0)], false, "path");
    let mut curve = vec![(0.0, 0.0)];
    let chart = t.plot_with(
        "precision-recall",
        &["precision"],
        "recall",
        "precision",
        &PlotOptions { y_range: Some((0.0, 1.0)), ..Default::default() },
    );
    chart.reference("share of positives", total_positive as f64 / (total_positive + total_negative) as f64);

    let mut true_positives = 0;
    let mut false_positives = 0;
    let mut area = 0.0;
    let mut i = 0;
    while i < order.len() {
        let threshold = scores[order[i]];
        t.set("threshold", threshold);
        // Everything scoring at least the threshold is let in together: tied examples move as one.
        while i < order.len() && scores[order[i]] == threshold {
            if positive[order[i]] {
                true_positives += 1;
                bars.mark(i, "done");
            } else {
                false_positives += 1;
                bars.mark(i, "rejected");
            }
            i += 1;
        }
        bars.pointer("threshold", i as i64 - 1);
        t.set("true positives", true_positives);
        t.set("false positives", false_positives);
        let x = false_positives as f64 / total_negative as f64;
        let y = true_positives as f64 / total_positive as f64;
        let (last_x, last_y) = curve[curve.len() - 1];
        area += (x - last_x) * (y + last_y) / 2.0;
        curve.push((x, y));
        roc.extend("ROC", x, y);
        chart.add(
            "precision",
            true_positives as f64 / total_positive as f64,
            true_positives as f64 / (true_positives + false_positives) as f64,
        );
    }

    let mut region = curve.clone();
    region.push((1.0, 0.0));
    roc.path_fill("area", &region, true, "path", true);
    t.set("AUC by trapezoids", area);
    t.set("AUC by pairs", pair_auc(&scores, &positive));
    t.note(format!(
        "The area under the curve is the share of positive-negative pairs the scores put in order, a tie counting half: {} pairs, the same number both ways",
        total_positive * total_negative
    ));
    if total_negative >= 4 * total_positive {
        t.note(format!(
            "With {total_negative} negatives to {total_positive} positives a small false positive rate is still many false positives: the ROC curve looks good while precision falls towards the share of positives"
        ));
    } else if area < 0.6 {
        t.note("The curve hugs the diagonal: the scores barely separate the classes, and the area is near one half");
    }
}
