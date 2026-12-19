//! The Viterbi algorithm: the most likely sequence of hidden states behind a sequence of observations.

use algoviz::prelude::*;

/// The cheapest sequence of states and what it costs.
type Decoding = (i64, Vec<usize>);

/// The first character of a name.
fn initial(name: &str) -> String {
    name.chars().take(1).collect()
}

/// Return the cost of the cheapest sequence of states that explains the observations, and that sequence.
///
/// Every number in the model is a cost: the negative logarithm of a probability, scaled and rounded to a
/// whole number. Adding costs multiplies probabilities, so the cheapest sequence is the most likely one.
/// start[s] is the cost of beginning in state s, transition[r][s] of moving from r to s, and emission[s][o]
/// of seeing symbol o while in state s. There must be at least one observation.
fn viterbi(
    states: &[String],
    symbols: &[String],
    start: &[i64],
    transition: &[Vec<i64>],
    emission: &[Vec<i64>],
    observations: &[usize],
    t: &Tracer,
) -> Decoding {
    let n = states.len();
    let steps = observations.len();
    let mut seen = String::new();
    let mut row_labels = Vec::new();
    let mut col_labels = Vec::new();
    for &o in observations {
        if !seen.is_empty() {
            seen.push(' ');
        }
        seen += &symbols[o];
        col_labels.push(initial(&symbols[o]));
    }
    t.set("observations", seen.as_str());
    for s in 0..n {
        row_labels.push(format!("{s} {}", initial(&states[s]))); // tiles are narrow: a number and an initial
    }
    let mut cost = t.table("cost", &row_labels, &col_labels); // cost[s][k]: the cheapest way to be in state s at step k
    let mut source = t.table("from", &row_labels, &col_labels); // from[s][k]: the state before s on that cheapest way
    for s in 0..n {
        cost.set(s, 0, start[s] + emission[s][observations[0]]);
    }

    for k in 1..steps {
        for s in 0..n {
            let mut best = -1;
            let mut best_from = 0;
            for r in 0..n {
                // the cheapest way to arrive in s: through which state r?
                let arrive = cost.get(r, k - 1) + transition[r][s];
                if best == -1 || arrive < best {
                    // on a tie the earlier state stays
                    best = arrive;
                    best_from = r;
                }
            }
            cost.set(s, k, best + emission[s][observations[k]]);
            source.set(s, k, best_from);
        }
    }

    // The cheapest cell of the last column ends the best sequence.
    let mut last = 0;
    let mut total = cost.get(0, steps - 1);
    for s in 1..n {
        let ending = cost.get(s, steps - 1);
        if ending < total {
            last = s;
            total = ending;
        }
    }
    t.set("total cost", total);

    // Walk back along the from-table: each cell names the state before it.
    let mut path = vec![0usize; steps];
    let mut state = last;
    for k in (0..steps).rev() {
        path[k] = state;
        cost.mark(state, k, "path");
        if k > 0 {
            state = source.get(state, k) as usize;
        }
    }
    let mut names = String::new();
    for &s in &path {
        if !names.is_empty() {
            names.push(' ');
        }
        names += &states[s];
    }
    t.set("states", names.as_str());
    (total, path)
}

fn matrix(rows: &Json) -> Vec<Vec<i64>> {
    rows.as_array().iter().map(|row| row.as_i64_vec()).collect()
}

pub fn run(input: &Json, t: &Tracer) {
    let observations: Vec<usize> = input["observations"].as_i64_vec().iter().map(|&o| o as usize).collect();
    viterbi(
        &input["states"].as_string_vec(),
        &input["symbols"].as_string_vec(),
        &input["start"].as_i64_vec(),
        &matrix(&input["transition"]),
        &matrix(&input["emission"]),
        &observations,
        t,
    );
}
