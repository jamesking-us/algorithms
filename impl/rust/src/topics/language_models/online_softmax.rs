//! Online softmax: the softmax of a row of attention scores, and the attention output it weights, computed
//! in one pass over the scores, a tile at a time. A running maximum keeps every exponent at or below zero; a
//! running sum and a running output are kept relative to that maximum and rescaled by exp(old - new) whenever
//! it grows. The whole row of scores is never needed at once, which is what lets tiled attention kernels keep
//! only one tile in fast memory. The result is checked against the ordinary two-pass computation.

use algoviz::prelude::*;

const MAX: usize = 0; // the columns of the running table
const RESCALE: usize = 1;
const SUM: usize = 2;
const OUT1: usize = 3;
const OUT2: usize = 4;
const COLUMNS: [&str; 5] = ["max m", "rescale", "sum l", "out 1", "out 2"];
const LARGEST_EXPONENT: f64 = 709.0; // exp of anything larger is beyond the largest double, about 1.8e308

/// The number to two decimal places without trailing zeros, written the same way in every language.
fn decimal(value: f64) -> String {
    let hundredths = (value.abs() * 100.0 + 0.5) as i64;
    let mut text = (hundredths / 100).to_string();
    if hundredths % 100 != 0 {
        text += &format!(".{}", hundredths % 100 / 10);
        if hundredths % 10 != 0 {
            text += &(hundredths % 10).to_string();
        }
    }
    if value < 0.0 && hundredths > 0 { format!("-{text}") } else { text }
}

/// How big a rescale factor is, for a note.
fn size_of(factor: f64) -> String {
    if factor >= 0.01 {
        return format!(" = {}", decimal(factor));
    }
    if factor == 0.0 {
        return ", which is 0 in a double: the earlier terms vanish".to_string();
    }
    ", less than 0.01".to_string()
}

struct Pass {
    m: f64,        // the final maximum
    sum: f64,      // the sum of exp(score - m)
    out: [f64; 2], // the sum of exp(score - m) times each value row
}

/// One pass over the scores, `tile` at a time. The attention output is out / sum.
fn online_pass(scores: &TracedArray, values: &TracedGrid, tile: usize, running: &mut TracedGrid, t: &Tracer) -> Pass {
    let n = scores.size();
    let mut p = Pass { m: 0.0, sum: 0.0, out: [0.0, 0.0] };
    let mut rescales = 0;
    let mut start = 0;
    while start < n {
        let end = (start + tile).min(n) - 1;
        scores.range("tile", start, end);
        let label = if end > start { format!("{}-{}", start + 1, end + 1) } else { (start + 1).to_string() };
        let row = running.add_labelled_row(&label);
        let mut seen = Vec::new(); // the tile is read once
        for i in start..=end {
            seen.push(scores.get(i));
        }
        let mut tile_max = seen[0];
        for &s in &seen {
            tile_max = tile_max.max(s);
        }
        if start == 0 {
            p.m = tile_max as f64;
            running.set_text(row, RESCALE, "-");
        } else if tile_max as f64 > p.m {
            // The old terms were relative to m; they must be relative to tile_max.
            let factor = fmath::exp(p.m - tile_max as f64);
            t.note(format!(
                "The maximum grows from {} to {tile_max}: everything summed so far is multiplied by exp({} - {tile_max}){}",
                decimal(p.m),
                decimal(p.m),
                size_of(factor)
            ));
            p.m = tile_max as f64;
            p.sum *= factor;
            p.out[0] *= factor;
            p.out[1] *= factor;
            rescales += 1;
            running.set_real(row, RESCALE, factor);
            running.mark(row, RESCALE, "active");
        } else {
            running.set_text(row, RESCALE, "-");
        }
        for (k, &s) in seen.iter().enumerate() {
            let weight = fmath::exp(s as f64 - p.m); // never more than 1
            let v1 = values.get(start + k, 0);
            let v2 = values.get(start + k, 1);
            p.sum += weight;
            p.out[0] += weight * v1 as f64;
            p.out[1] += weight * v2 as f64;
        }
        running.set_real(row, MAX, p.m);
        running.set_real(row, SUM, p.sum);
        running.set_real(row, OUT1, p.out[0]);
        running.set_real(row, OUT2, p.out[1]);
        start += tile;
    }
    scores.range("tile", 1, 0);
    t.set("rescales", rescales);
    p
}

/// The ordinary computation, for checking: find the maximum, then sum exp(score - maximum) and the
/// weighted values, then divide.
fn two_pass(scores: &[i64], values: &[Vec<i64>]) -> [f64; 2] {
    let mut m = scores[0];
    for &s in scores {
        m = m.max(s);
    }
    let mut total = 0.0;
    let mut out0 = 0.0;
    let mut out1 = 0.0;
    for i in 0..scores.len() {
        let weight = fmath::exp((scores[i] - m) as f64);
        total += weight;
        out0 += weight * values[i][0] as f64;
        out1 += weight * values[i][1] as f64;
    }
    [out0 / total, out1 / total]
}

/// The softmax itself, from the final m and l: this needs a second read of every score.
fn probabilities(scores: &TracedArray, values: &mut TracedGrid, m: f64, total: f64, column: usize) -> Vec<f64> {
    let mut result = Vec::new();
    for i in 0..scores.size() {
        let score = scores.get(i);
        let p = fmath::exp(score as f64 - m) / total;
        values.set_real(i, column, p);
        result.push(p);
    }
    result
}

pub fn run(input: &Json, t: &Tracer) {
    t.legend("active", "Rescaled");
    let raw_scores = input["scores"].as_i64_vec();
    let raw_values: Vec<Vec<i64>> = input["values"].as_array().iter().map(Json::as_i64_vec).collect();
    let tile = input["tile"].as_usize();
    let n = raw_scores.len();
    let labels: Vec<String> = (0..n).map(|i| format!("k{}", i + 1)).collect();
    let scores = t.labelled_array("scores", raw_scores.clone(), &labels);
    let mut values = t.table("values", &labels, &["v1", "v2", "weight"]);
    for i in 0..n {
        values.set(i, 0, raw_values[i][0]);
        values.set(i, 1, raw_values[i][1]);
    }
    let mut running = t.table("running", NO_LABELS, &COLUMNS);
    t.set("tile size", tile);
    let mut largest = raw_scores[0];
    for &s in &raw_scores {
        largest = largest.max(s);
    }
    if largest as f64 > LARGEST_EXPONENT {
        let digits = (largest as f64 / fmath::log(10.0)) as i64;
        t.note(format!(
            "A naive softmax would start with exp({largest}), about 10^{digits}: beyond the largest double (about \
             1.8 x 10^308). It overflows to infinity and infinity / infinity is not a number. Subtracting the \
             maximum first keeps every exponent at or below 0"
        ));
    }
    let p = online_pass(&scores, &values, tile, &mut running, t);
    let result = [p.out[0] / p.sum, p.out[1] / p.sum];
    let row = running.add_labelled_row("o / l");
    running.set_real(row, OUT1, result[0]);
    running.set_real(row, OUT2, result[1]);
    running.mark(row, OUT1, "done");
    running.mark(row, OUT2, "done");
    let expected = two_pass(&raw_scores, &raw_values);
    let gap = (result[0] - expected[0]).abs().max((result[1] - expected[1]).abs());
    let agreement = if gap < 1e-12 { "equal to 12 decimal places" } else { "different" };
    t.note(format!(
        "Attention output ({}, {}) after one pass; the two-pass computation gives ({}, {}): {agreement}. The \
         weights themselves need a second read of the scores",
        decimal(result[0]),
        decimal(result[1]),
        decimal(expected[0]),
        decimal(expected[1])
    ));
    probabilities(&scores, &mut values, p.m, p.sum, 2);
}
