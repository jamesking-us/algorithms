//! Gated recurrent unit: one GRU cell unrolled over a short sequence, with two gates deciding what to keep and what to replace.
//!
//! At every step the cell reads the input x and its previous state h, and computes three numbers, each from its
//! own weights: the reset gate r and the update gate z (sigmoids, between 0 and 1) and a candidate n (tanh,
//! between -1 and 1). The reset gate decides how much of the old state the candidate may see: n is computed
//! from x and r * h. The new state is z * h + (1 - z) * n: keep a fraction z of the old state and fill the rest
//! with the candidate. There is no separate memory as in an LSTM: the state h is both the memory and the output.

use algoviz::prelude::*;

const GATES: [&str; 3] = ["reset", "update", "candidate"];
const ROWS: [&str; 6] = ["x", "reset r", "update z", "r * h", "candidate n", "hidden h"];

/// w_x * x + w_h * h + bias, with the weights read from row `row`.
fn weighted_sum(weights: &TracedGrid, row: usize, x: f64, h: f64) -> f64 {
    let w_x = weights.get_real(row, 0);
    let w_h = weights.get_real(row, 1);
    let bias = weights.get_real(row, 2);
    w_x * x + w_h * h + bias
}

/// Step k of the sequence: from the input and the state before, the new state.
fn step(weights: &TracedGrid, table: &mut TracedGrid, k: usize, x: f64, mut h: f64) -> f64 {
    let r = fmath::sigmoid(weighted_sum(weights, 0, x, h));
    table.set_real(1, k, r);
    let z = fmath::sigmoid(weighted_sum(weights, 1, x, h));
    table.set_real(2, k, z);
    let seen = r * h; // the part of the old state the candidate is allowed to see
    table.set_real(3, k, seen);
    let n = fmath::tanh(weighted_sum(weights, 2, x, seen));
    table.set_real(4, k, n);
    h = z * h + (1.0 - z) * n; // keep a fraction z of the old state, take the rest from the candidate
    table.set_real(5, k, h);
    h
}

pub fn run(input: &Json, t: &Tracer) {
    let weights = t.grid(
        "weights",
        &Json::object(vec![
            ("values", input["weights"].clone()),
            ("row_labels", Json::from(GATES)),
            ("col_labels", Json::from(["w_x", "w_h", "bias"])),
        ]),
    );
    // One column per step, and column 0 for the state before the first step. Row 0 holds the inputs.
    let xs = input["sequence"].as_array();
    let steps = xs.len();
    let mut values = Vec::new();
    let mut inputs = vec![Json::Null];
    for x in xs {
        inputs.push(Json::from(x.as_f64()));
    }
    values.push(Json::Array(inputs));
    for _ in 1..ROWS.len() {
        values.push(Json::Array(vec![Json::Null; steps + 1]));
    }
    let columns: Vec<String> = (0..=steps).map(|k| k.to_string()).collect();
    let mut table = t.grid(
        "steps",
        &Json::object(vec![
            ("values", Json::Array(values)),
            ("row_labels", Json::from(ROWS)),
            ("col_labels", Json::from(columns)),
        ]),
    );
    let chart = t.plot("state", &["hidden h", "update z"], "step", "value");
    let mut h = 0.0;
    table.set_real(5, 0, h);
    chart.add("hidden h", 0, h);
    for k in 1..=steps {
        let x = table.get_real(0, k);
        h = step(&weights, &mut table, k, x, h);
        chart.add("hidden h", k, h);
        chart.add("update z", k, table.real_value(2, k));
    }
}
