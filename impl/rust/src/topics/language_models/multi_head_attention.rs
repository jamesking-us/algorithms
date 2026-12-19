//! Causal multi-head attention: several attention heads read the same sentence side by side, each
//! through its own query, key and value projections, so each can look for something different. The
//! causal mask hides every later token from every head: a model that writes text must not see ahead.
//!
//! The projections are set by hand in the input so that each head's pattern is easy to name; a trained
//! model learns its own, and they are rarely this tidy.

use algoviz::prelude::*;

const ATTENDED: i64 = 25; // a weight of this many percent or more is highlighted

type Vector = Vec<f64>;
type Matrix = Vec<Vector>;

struct Head {
    name: String,
    query: Matrix,
    key: Matrix,
    value: Matrix,
}

/// A projection matrix times an embedding.
fn project(matrix: &Matrix, vector: &Vector) -> Vector {
    let mut out = Vec::new();
    for row in matrix {
        let mut total = 0.0;
        for c in 0..vector.len() {
            total += row[c] * vector[c];
        }
        out.push(total);
    }
    out
}

fn percent(weight: f64) -> i64 {
    (weight * 100.0 + 0.5).floor() as i64
}

/// The value to two decimal places, for display.
fn rounded(value: f64) -> f64 {
    (value * 100.0 + 0.5).floor() / 100.0
}

/// One head. Row i of `weights` says how much token i takes from each token; the result is
/// the mix of the tokens' value vectors by those weights.
fn attend(x: &Matrix, head: &Head, causal: bool, weights: &mut TracedGrid) -> Matrix {
    let n = x.len();
    let mut keys = Vec::new();
    let mut values = Vec::new();
    for row in x {
        keys.push(project(&head.key, row));
        values.push(project(&head.value, row));
    }
    let mut mixed = Vec::new();
    for i in 0..n {
        let query = project(&head.query, &x[i]);
        let seen = if causal { i + 1 } else { n }; // the causal mask: token i sees tokens 0..i only

        // Scores are dot products of the query with each visible key; a softmax turns them into weights.
        let mut scores = Vec::new();
        for key in keys.iter().take(seen) {
            let mut dot = 0.0;
            for c in 0..query.len() {
                dot += query[c] * key[c];
            }
            scores.push(dot);
        }
        let mut largest = scores[0];
        for &score in &scores {
            if largest < score {
                largest = score;
            }
        }
        let mut raised = Vec::new();
        for &score in &scores {
            raised.push(fmath::exp(score - largest));
        }
        let mut total = 0.0;
        for &value in &raised {
            total += value;
        }

        let mut out = vec![0.0; values[0].len()];
        for j in 0..seen {
            let weight = raised[j] / total;
            weights.set(i, j, percent(weight));
            if percent(weight) >= ATTENDED {
                weights.mark(i, j, if j > i { "frontier" } else { "done" });
            }
            for c in 0..out.len() {
                out[c] += weight * values[j][c];
            }
        }
        for j in seen..n {
            weights.mark(i, j, "rejected");
        }
        mixed.push(out);
    }
    mixed
}

fn matrix_of(rows: &Json) -> Matrix {
    rows.as_array().iter().map(|row| row.as_f64_vec()).collect()
}

pub fn run(input: &Json, t: &Tracer) {
    t.legend("done", &format!("Weight of {ATTENDED}% or more"));
    t.legend("rejected", "Masked: a later token");
    t.legend("frontier", "Looks at a later token");
    let tokens = input["tokens"].as_string_vec();
    let n = tokens.len();
    let x = matrix_of(&input["embeddings"]); // one vector per token: its position and what kind of word it is
    let mut heads = Vec::new();
    for item in input["heads"].as_array() {
        heads.push(Head {
            name: item["name"].as_str().to_string(),
            query: matrix_of(&item["query"]),
            key: matrix_of(&item["key"]),
            value: matrix_of(&item["value"]),
        });
    }
    let causal = input["causal"].as_bool();
    t.set("causal mask", causal);
    let mut tables = Vec::new();
    for head in &heads {
        tables.push(t.table(&head.name, &tokens, &tokens));
    }
    let mut columns = Vec::new();
    for (h, head) in heads.iter().enumerate() {
        for c in 0..head.value.len() {
            columns.push(format!("{}.{}", h + 1, c + 1));
        }
    }
    let mut output = t.table("output", &tokens, &columns);

    // Every head works alone on the same embeddings; the layer's output puts their results side by side.
    let mut first = 0;
    for (h, head) in heads.iter().enumerate() {
        t.set("head", head.name.as_str());
        let mixed = attend(&x, head, causal, &mut tables[h]);
        for (i, row) in mixed.iter().enumerate().take(n) {
            for (c, &value) in row.iter().enumerate() {
                output.set_real(i, first + c, rounded(value));
            }
        }
        first += head.value.len();
    }
}
