//! LSTM: one long short-term memory cell unrolled over a short sequence, with its gates deciding what to forget, write and show.
//!
//! At every step the cell reads the input x and its own previous output h, and computes four numbers, each
//! from its own weights: the forget gate f, the input gate i and the output gate o (sigmoids, between 0 and 1)
//! and a candidate value g (tanh, between -1 and 1). The memory c is then f * c + i * g: keep a fraction f of
//! what was there and write a fraction i of the candidate. The output is h = o * tanh(c). Because c is carried
//! forward by multiplication with f alone, it can hold a value unchanged for as long as f stays near 1.

use algoviz::prelude::*;

const GATES: [&str; 4] = ["forget", "input", "candidate", "output"];
const ROWS: [&str; 7] = ["x", "forget f", "input i", "candidate g", "output o", "cell c", "hidden h"];

/// The weighted sum for one gate: w_x * x + w_h * h + bias, with the weights read from row `row`.
fn gate(weights: &TracedGrid, row: usize, x: f64, h: f64) -> f64 {
    let w_x = weights.get_real(row, 0);
    let w_h = weights.get_real(row, 1);
    let bias = weights.get_real(row, 2);
    w_x * x + w_h * h + bias
}

/// Step k of the sequence: from the input and the state before, the new cell state and output.
fn step(weights: &TracedGrid, table: &mut TracedGrid, k: usize, x: f64, c: &mut f64, h: &mut f64) {
    let f = fmath::sigmoid(gate(weights, 0, x, *h));
    table.set_real(1, k, f);
    let i = fmath::sigmoid(gate(weights, 1, x, *h));
    table.set_real(2, k, i);
    let g = fmath::tanh(gate(weights, 2, x, *h));
    table.set_real(3, k, g);
    let o = fmath::sigmoid(gate(weights, 3, x, *h));
    table.set_real(4, k, o);
    *c = f * *c + i * g; // keep part of the old memory, write part of the candidate
    table.set_real(5, k, *c);
    *h = o * fmath::tanh(*c); // show part of the memory
    table.set_real(6, k, *h);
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
    let chart = t.plot("state", &["cell c", "hidden h"], "step", "value");
    let mut c = 0.0;
    let mut h = 0.0;
    table.set_real(5, 0, c);
    table.set_real(6, 0, h);
    chart.add("cell c", 0, c);
    chart.add("hidden h", 0, h);
    for k in 1..=steps {
        let x = table.get_real(0, k);
        step(&weights, &mut table, k, x, &mut c, &mut h);
        chart.add("cell c", k, c);
        chart.add("hidden h", k, h);
    }
}
