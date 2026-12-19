//! Rotary position encoding: a query at position m and a key at position n are each turned by an
//! angle proportional to their position before their dot product is taken. The product then depends
//! only on the distance n - m: move both by the same amount and the score does not change. Adding a
//! position vector instead, the older way, gives a score that changes when both are moved.
//!
//! Only the position arithmetic is shown: the query and key vectors are given, no model computes them.

use algoviz::prelude::*;

// The first columns of the scores table; the score is in the last.
const QUERY_AT: usize = 0;
const KEY_AT: usize = 1;
const DISTANCE: usize = 2;

type Vector = [f64; 2];

struct Pair {
    query: Vector,
    key: Vector,
    theta: f64,
}

/// The value to three decimal places, so that scores that differ only in the last bits read the same.
fn rounded(value: f64) -> f64 {
    (value * 1000.0 + 0.5).floor() / 1000.0
}

/// The vector turned anticlockwise by `angle`.
fn rotate(v: &Vector, angle: f64) -> Vector {
    let c = fmath::cos(angle);
    let s = fmath::sin(angle);
    [v[0] * c - v[1] * s, v[0] * s + v[1] * c]
}

/// Rotary encoding: turn the vector by position * theta.
fn rotary(v: &Vector, position: i64, theta: f64) -> Vector {
    rotate(v, position as f64 * theta)
}

/// Absolute encoding: add the position's own vector, (cos, sin) of position * theta.
fn additive(v: &Vector, position: i64, theta: f64) -> Vector {
    let c = fmath::cos(position as f64 * theta);
    let s = fmath::sin(position as f64 * theta);
    [v[0] + c, v[1] + s]
}

fn encode(v: &Vector, position: i64, theta: f64, mode: &str) -> Vector {
    if mode == "rotary" { rotary(v, position, theta) } else { additive(v, position, theta) }
}

/// The attention score of a query at position m with a key at position n: the dot products of
/// the encoded pairs, added up.
fn score(pairs: &[Pair], m: i64, n: i64, mode: &str) -> f64 {
    let mut total = 0.0;
    for pair in pairs {
        let q = encode(&pair.query, m, pair.theta, mode);
        let k = encode(&pair.key, n, pair.theta, mode);
        total += q[0] * k[0] + q[1] * k[1];
    }
    total
}

/// Score every case, showing each pair's query and key where the encoding puts them.
fn compare(
    pairs: &[Pair],
    cases: &[(i64, i64)],
    mode: &str,
    planes: &mut [TracedPlane],
    table: &mut TracedGrid,
    chart: &TracedPlot,
) -> Vec<f64> {
    let mut dots = Vec::new();
    for (p, pair) in pairs.iter().enumerate() {
        let q = planes[p].add_with(pair.query[0], pair.query[1], "q", "diamond");
        let k = planes[p].add_with(pair.key[0], pair.key[1], "k", "dot");
        dots.push([q, k]);
    }
    let last = table.cols() - 1; // the column of the score
    let mut scores: Vec<f64> = Vec::new();
    for (i, &(m, n)) in cases.iter().enumerate() {
        let row = table.add_labelled_row(&(i + 1).to_string());
        table.set(row, QUERY_AT, m);
        table.set(row, KEY_AT, n);
        table.set(row, DISTANCE, n - m);
        for (p, pair) in pairs.iter().enumerate() {
            let q = encode(&pair.query, m, pair.theta, mode);
            let k = encode(&pair.key, n, pair.theta, mode);
            planes[p].move_to(dots[p][0], q[0], q[1]);
            planes[p].path("query", &[(0.0, 0.0), (q[0], q[1])], false, "pivot");
            planes[p].move_to(dots[p][1], k[0], k[1]);
            planes[p].path("key", &[(0.0, 0.0), (k[0], k[1])], false, "tree");
            planes[p].pair(dots[p][0], dots[p][1]);
            if pairs.len() > 1 {
                table.set_real(row, DISTANCE + 1 + p, rounded(q[0] * k[0] + q[1] * k[1]));
            }
        }
        let value = rounded(score(pairs, m, n, mode));
        scores.push(value);
        table.set_real(row, last, value);
        // Does this case score the same as an earlier one with the same distance between the positions?
        for j in 0..i {
            if cases[j].1 - cases[j].0 == n - m {
                table.mark(row, last, if scores[j] == value { "done" } else { "rejected" });
                break;
            }
        }
        chart.add("score", (i + 1) as f64, value);
    }
    scores
}

pub fn run(input: &Json, t: &Tracer) {
    t.legend("pivot", "Query");
    t.legend("tree", "Key");
    t.legend("done", "Same distance, same score");
    t.legend("rejected", "Same distance, different score");
    let mut pairs = Vec::new();
    for item in input["pairs"].as_array() {
        pairs.push(Pair {
            query: [item["query"][0].as_f64(), item["query"][1].as_f64()],
            key: [item["key"][0].as_f64(), item["key"][1].as_f64()],
            theta: item["theta"].as_f64(),
        });
    }
    let mode = input["mode"].as_str();
    let mut planes = Vec::new();
    let mut columns = vec!["query at".to_string(), "key at".to_string(), "distance".to_string()];
    for p in 0..pairs.len() {
        let name = if pairs.len() > 1 { format!("pair {}", p + 1) } else { "vectors".to_string() };
        planes.push(t.plane(&name, &input["plane"]));
        if pairs.len() > 1 {
            columns.push(format!("pair {}", p + 1));
        }
    }
    columns.push("score".to_string());
    let mut table = t.table("scores", NO_LABELS, &columns);
    let chart = t.plot("score of each case", &["score"], "case", "score");
    t.set("encoding", mode);
    let mut cases = Vec::new();
    for item in input["cases"].as_array() {
        cases.push((item[0].as_i64(), item[1].as_i64()));
    }
    compare(&pairs, &cases, mode, &mut planes, &mut table, &chart);
}
