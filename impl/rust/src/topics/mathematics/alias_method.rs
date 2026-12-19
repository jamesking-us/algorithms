//! The alias method (Vose's version): rearrange n probabilities into n columns of equal height, each holding
//! at most two outcomes, so that a sample takes one uniform column and one biased coin, whatever n is.
//!
//! Shares are kept exactly as integers: a weight w out of a total W becomes w * n, and a full column is W.

use algoviz::prelude::*;

type Box = Vec<(f64, f64)>;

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

/// The rectangle of column i from height lo to height hi.
fn bar(i: usize, lo: f64, hi: f64) -> Box {
    let i = i as f64;
    vec![(i + 0.1, lo), (i + 0.9, lo), (i + 0.9, hi), (i + 0.1, hi)]
}

fn index_of(labels: &[String], label: &str) -> usize {
    labels.iter().position(|l| l == label).unwrap_or(labels.len())
}

struct Table {
    own: Vec<i64>,                   // each column's own share, out of the total weight
    alias: Vec<Option<usize>>,       // the outcome that fills the rest of the column, if any
    own_point: Vec<usize>,           // the plane point for the column's own part
    alias_point: Vec<Option<usize>>, // the plane point for its alias part, if any
}

/// Vose's construction.
fn build(plane: &mut TracedPlane, labels: &[String], weights: &[i64], t: &Tracer) -> Table {
    let n = weights.len();
    let mut total = 0;
    for &w in weights {
        total += w;
    }
    let mut scaled = Vec::new(); // the share of each outcome, times n: a full column is `total`
    for &w in weights {
        scaled.push(w * n as i64);
    }
    let mut table = Table { own: vec![0; n], alias: vec![None; n], own_point: vec![0; n], alias_point: vec![None; n] };
    let mut small = t.symbol_stack("small");
    let mut large = t.symbol_stack("large");
    for i in 0..n {
        plane.path_fill(
            &labels[i],
            &bar(i, 0.0, scaled[i] as f64 / total as f64),
            true,
            if scaled[i] < total { "frontier" } else { "visited" },
            true,
        );
    }
    for i in 0..n {
        if scaled[i] < total {
            small.push(&labels[i]);
        } else {
            large.push(&labels[i]);
        }
    }
    t.note(
        "Each outcome's probability times n is drawn as a bar: a full column is 1. Bars below 1 go on the small list, the rest on the large list",
    );
    while !small.is_empty() && !large.is_empty() {
        let lo = index_of(labels, &small.pop());
        let hi = index_of(labels, &large.pop());
        table.own[lo] = scaled[lo];
        table.alias[lo] = Some(hi);
        let top = scaled[lo] as f64 / total as f64;
        plane.path_fill(&labels[lo], &bar(lo, 0.0, top), true, "done", true);
        plane.path_fill(&format!("{} in column {}", labels[hi], labels[lo]), &bar(lo, top, 1.0), true, "path", true);
        table.own_point[lo] = plane.add_with(lo as f64 + 0.5, top / 2.0, labels[lo].as_str(), "dot");
        table.alias_point[lo] =
            Some(plane.add_with(lo as f64 + 0.5, (top + 1.0) / 2.0, labels[hi].as_str(), "diamond"));
        scaled[hi] = scaled[hi] + scaled[lo] - total; // what the large one gave away to fill the column
        plane.path_fill(
            &labels[hi],
            &bar(hi, 0.0, scaled[hi] as f64 / total as f64),
            true,
            if scaled[hi] < total { "frontier" } else { "visited" },
            true,
        );
        if scaled[hi] < total {
            small.push(&labels[hi]);
        } else {
            large.push(&labels[hi]);
        }
    }
    // Whatever is left is exactly full: the shares always add up to n columns.
    for stack in [&mut large, &mut small] {
        while !stack.is_empty() {
            let i = index_of(labels, &stack.pop());
            table.own[i] = total;
            plane.path_fill(&labels[i], &bar(i, 0.0, 1.0), true, "done", true);
            table.own_point[i] = plane.add_with(i as f64 + 0.5, 0.5, labels[i].as_str(), "dot");
        }
    }
    table
}

/// One draw: a column uniformly at random, then a coin that keeps the column's own outcome with probability
/// own / total. Returns the outcome and the column.
fn sample(table: &Table, total: i64, prng: &mut Prng) -> (usize, usize) {
    let column = prng.next_int(table.own.len());
    let coin = prng.next_int(total);
    (if coin < table.own[column] { column } else { table.alias[column].unwrap() }, column)
}

/// The plain way to draw: a point along the weights laid end to end, found by walking the running sum.
/// Returns the number of comparisons.
fn linear_search(weights: &[i64], prng: &mut Prng) -> i64 {
    let mut total = 0;
    for &w in weights {
        total += w;
    }
    let point = prng.next_int(total);
    let mut running = 0;
    for i in 0..weights.len() {
        running += weights[i];
        if point < running {
            return i as i64 + 1;
        }
    }
    weights.len() as i64
}

/// Build the table, draw `samples` outcomes from it and return how often each came up.
fn alias_method(labels: &[String], weights: &[i64], samples: i64, shown: i64, prng: &mut Prng, t: &Tracer) -> Vec<i64> {
    let n = weights.len();
    let mut total = 0;
    for &w in weights {
        total += w;
    }
    let tallest = (*weights.iter().max().unwrap() * n as i64) as f64 / total as f64;
    let mut plane = t.plane(
        "columns",
        &Json::object(vec![
            ("x_min", Json::from(0)),
            ("x_max", Json::from(n)),
            ("y_min", Json::from(0)),
            ("y_max", Json::from(1.15 * 1.0f64.max(tallest))),
            ("x_label", Json::from("column")),
            ("y_label", Json::from("probability times n")),
        ]),
    );
    plane.path("full", &[(0.0, 1.0), (n as f64, 1.0)], false, None);
    let table = build(&mut plane, labels, weights, t);
    t.note(format!(
        "Every column is full and holds at most two outcomes. To sample: pick a column (1 in {n}), then keep its own outcome with probability equal to its own height, else take its alias"
    ));
    let mut counts = vec![0; n];
    let mut histogram = t.labelled_array("samples", counts.clone(), labels);
    for k in 0..samples {
        if k == shown {
            t.note(format!("Skipping ahead: {} more samples, each one column and one coin", samples - shown));
            t.pause();
        }
        let (outcome, column) = sample(&table, total, prng);
        counts[outcome] += 1;
        if k < shown {
            plane.probe(if outcome == column { table.own_point[column] } else { table.alias_point[column].unwrap() });
            histogram.set(outcome, counts[outcome]);
        }
    }
    t.resume();
    for i in 0..n {
        histogram.set(i, counts[i]);
    }
    let mut check = t.table("check", &["target", "drawn"], labels);
    for i in 0..n {
        check.set(0, i, samples * weights[i] / total);
        check.set(1, i, counts[i]);
    }
    let mut comparisons = 0;
    for _ in 0..samples {
        comparisons += linear_search(weights, prng);
    }
    t.set("linear search comparisons", comparisons);
    t.note(format!(
        "The target row is samples x probability, rounded down. Drawing the same number by walking the running sum took {} comparisons per sample on average; the alias table takes one column and one coin, however many outcomes there are",
        decimal(comparisons as f64 / samples as f64)
    ));
    counts
}

pub fn run(input: &Json, t: &Tracer) {
    t.legend("frontier", "Below 1: small");
    t.legend("visited", "1 or more: large");
    t.legend("done", "Own share");
    t.legend("path", "Alias share");
    let labels = input["labels"].as_string_vec();
    let mut prng = Prng::new(input["seed"].as_u64());
    alias_method(
        &labels,
        &input["weights"].as_i64_vec(),
        input["samples"].as_i64(),
        input["shown"].as_i64(),
        &mut prng,
        t,
    );
}
