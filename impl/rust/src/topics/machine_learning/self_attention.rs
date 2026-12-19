//! Self-attention: every token scores every other token, turns the scores into weights with a softmax, and takes the weighted mix of their values.

use algoviz::prelude::*;

const SCALE: f64 = 0.5; // 1 / √d for vectors of d = 4 numbers, so that scores do not grow with the length of the vectors

fn mark_row(table: &TracedGrid, row: usize, state: &str) {
    for c in 0..table.cols() {
        table.mark(row, c, state);
    }
}

/// The traced tables of one attention layer.
struct Tables {
    queries: TracedGrid,
    keys: TracedGrid,
    values: TracedGrid,
    scores: TracedGrid,
    weights: TracedGrid,
    output: TracedGrid,
}

/// Fill `output` row by row: row i is the mix of the value rows, weighted by how well query i matches each key.
///
/// With `causal` a token may only look at itself and the tokens before it, as in a model that writes text.
fn attention(tables: &mut Tables, t: &Tracer, causal: bool) {
    let Tables { queries, keys, values, scores, weights, output } = tables;
    let n = queries.rows();
    let d = queries.cols();
    for i in 0..n {
        mark_row(queries, i, "active");
        let seen = if causal { i + 1 } else { n };

        // Scores: the dot product of query i with every key, scaled by 1/√d.
        for j in 0..n {
            if j >= seen {
                scores.mark(i, j, "rejected"); // a later token: masked out
                weights.mark(i, j, "rejected");
                continue;
            }
            let mut dot = 0.0;
            for c in 0..d {
                dot += queries.real_value(i, c) * keys.real_value(j, c);
            }
            scores.set_real(i, j, dot * SCALE);
        }

        // Softmax along the row. Subtracting the largest score first keeps exp from overflowing
        // and changes nothing else: the common factor cancels when the row is divided by its sum.
        let mut largest = scores.real_value(i, 0);
        for j in 1..seen {
            if largest < scores.real_value(i, j) {
                largest = scores.real_value(i, j);
            }
        }
        t.set("largest score", largest);
        let mut total = 0.0;
        for j in 0..seen {
            let raised = fmath::exp(scores.get_real(i, j) - largest);
            weights.set_real(i, j, raised);
            total += raised;
        }
        t.set("row sum", total);
        for j in 0..seen {
            weights.set_real(i, j, weights.real_value(i, j) / total);
        }

        // The output for token i: each value row times its weight, added up.
        for c in 0..d {
            let mut mixed = 0.0;
            for j in 0..seen {
                mixed += weights.real_value(i, j) * values.real_value(j, c);
            }
            output.set_real(i, c, mixed);
        }
        mark_row(queries, i, "idle");
    }
    t.set("largest score", Json::Null);
    t.set("row sum", Json::Null);
}

pub fn run(input: &Json, t: &Tracer) {
    let queries = t.grid("queries", &input["queries"]);
    let keys = t.grid("keys", &input["keys"]);
    let values = t.grid("values", &input["values"]);
    let tokens = input["queries"]["row_labels"].as_string_vec();
    let scores = t.table("scores", &tokens, &tokens);
    let weights = t.table("weights", &tokens, &tokens);
    let output = t.table("output", &tokens, &input["values"]["col_labels"].as_string_vec());
    let causal = input["causal"].as_bool();
    t.set("causal", causal);
    let mut tables = Tables { queries, keys, values, scores, weights, output };
    attention(&mut tables, t, causal);
}
