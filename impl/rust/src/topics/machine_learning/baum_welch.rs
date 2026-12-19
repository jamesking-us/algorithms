//! Baum-Welch: learn the probabilities of a hidden Markov model from a sequence of observations alone.
//!
//! Each round is one step of expectation-maximisation. The forward table holds alpha[s][t], the probability of
//! the first t + 1 observations ending in state s; the backward table holds beta[s][t], the probability of the
//! rest given state s at step t. Their product, divided by the probability of the whole sequence, is how likely
//! state s was at step t. Adding these up gives expected counts: how often each state started the sequence,
//! moved to each state, and showed each symbol. Dividing the counts by their totals gives the new model. The
//! probability of the observations can only go up from one round to the next.

use algoviz::prelude::*;

/// start[s], transition[r][s] and emission[s][o], kept in one table: one row per state.
struct Model {
    table: TracedGrid,
    n: usize,
    m: usize,
}

impl Model {
    fn start(&self, s: usize) -> f64 {
        self.table.real_value(s, 0)
    }
    fn transition(&self, r: usize, s: usize) -> f64 {
        self.table.real_value(r, 1 + s)
    }
    fn emission(&self, s: usize, o: usize) -> f64 {
        self.table.real_value(s, 1 + self.n + o)
    }
}

/// alpha[s][t] = P(o_0 .. o_t, state s at t). Returns P(all observations).
fn forward(model: &Model, alpha: &mut TracedGrid, observations: &[usize]) -> f64 {
    let steps = observations.len();
    for s in 0..model.n {
        alpha.set_real(s, 0, model.start(s) * model.emission(s, observations[0]));
    }
    for t in 1..steps {
        for s in 0..model.n {
            let mut total = 0.0;
            for r in 0..model.n {
                total += alpha.real_value(r, t - 1) * model.transition(r, s);
            }
            alpha.set_real(s, t, total * model.emission(s, observations[t]));
        }
    }
    let mut likelihood = 0.0;
    for s in 0..model.n {
        likelihood += alpha.real_value(s, steps - 1);
    }
    likelihood
}

/// beta[s][t] = P(o_t+1 .. o_T-1 | state s at t).
fn backward(model: &Model, beta: &mut TracedGrid, observations: &[usize]) {
    let last = observations.len() - 1;
    for s in 0..model.n {
        beta.set_real(s, last, 1.0);
    }
    for t in (0..last).rev() {
        for s in 0..model.n {
            let mut total = 0.0;
            for r in 0..model.n {
                total += model.transition(s, r) * model.emission(r, observations[t + 1]) * beta.real_value(r, t + 1);
            }
            beta.set_real(s, t, total);
        }
    }
}

/// Fill the counts table, laid out like the model: expected starts, moves and emissions of each state.
fn expected_counts(
    model: &Model,
    alpha: &TracedGrid,
    beta: &TracedGrid,
    counts: &mut TracedGrid,
    observations: &[usize],
    likelihood: f64,
) {
    let n = model.n;
    let steps = observations.len();
    for s in 0..n {
        counts.set_real(s, 0, alpha.real_value(s, 0) * beta.real_value(s, 0) / likelihood);
    }
    for r in 0..n {
        for s in 0..n {
            let mut total = 0.0; // expected number of moves r -> s: the sum over t of xi_t(r, s)
            for t in 0..steps - 1 {
                total += alpha.real_value(r, t)
                    * model.transition(r, s)
                    * model.emission(s, observations[t + 1])
                    * beta.real_value(s, t + 1);
            }
            counts.set_real(r, 1 + s, total / likelihood);
        }
    }
    for s in 0..n {
        for o in 0..model.m {
            let mut total = 0.0; // expected number of times state s shows symbol o: the sum of gamma_t(s) where o_t = o
            for t in 0..steps {
                if observations[t] == o {
                    total += alpha.real_value(s, t) * beta.real_value(s, t);
                }
            }
            counts.set_real(s, 1 + n + o, total / likelihood);
        }
    }
}

/// Each part of each row of the model becomes the matching counts divided by their total.
fn re_estimate(model: &mut Model, counts: &TracedGrid) {
    let n = model.n;
    let mut starts = 0.0;
    for s in 0..n {
        starts += counts.real_value(s, 0);
    }
    for s in 0..n {
        model.table.set_real(s, 0, counts.real_value(s, 0) / starts);
    }
    let parts = [(1, 1 + n), (1 + n, 1 + n + model.m)];
    for (lo, hi) in parts {
        for s in 0..n {
            let mut total = 0.0;
            for c in lo..hi {
                total += counts.real_value(s, c);
            }
            if total == 0.0 {
                continue; // the state is never visited: keep its old probabilities
            }
            for c in lo..hi {
                model.table.set_real(s, c, counts.real_value(s, c) / total);
            }
        }
    }
}

/// The tables a round fills in.
struct Tables {
    alpha: TracedGrid,
    beta: TracedGrid,
    counts: TracedGrid,
}

/// Run the rounds; show the first `shown` in full and only the log-likelihood of the others.
fn baum_welch(
    model: &mut Model,
    tables: &mut Tables,
    chart: &TracedPlot,
    t: &Tracer,
    observations: &[usize],
    rounds: i64,
    shown: i64,
) -> f64 {
    let Tables { alpha, beta, counts } = tables;
    let mut log_likelihood;
    for round in 1..=rounds {
        if round > shown {
            t.pause();
        }
        let likelihood = forward(model, alpha, observations);
        log_likelihood = fmath::log(likelihood);
        t.resume();
        chart.add("log-likelihood", round - 1, log_likelihood);
        t.set("log-likelihood", log_likelihood);
        if round > shown {
            t.pause();
        }
        backward(model, beta, observations);
        expected_counts(model, alpha, beta, counts, observations, likelihood);
        re_estimate(model, counts);
        t.resume();
        t.set("round", round);
        if round == shown && rounds > shown {
            t.note("Skipping ahead: from here on only the log-likelihood is shown");
        }
    }
    // The model as it ends up, after the rounds that were not shown.
    for r in 0..model.n {
        for c in 0..model.table.cols() {
            let value = model.table.real_value(r, c);
            model.table.set_real(r, c, value);
        }
    }
    log_likelihood = fmath::log(forward(model, alpha, observations));
    chart.add("log-likelihood", rounds, log_likelihood);
    t.set("log-likelihood", log_likelihood);
    log_likelihood
}

pub fn run(input: &Json, t: &Tracer) {
    let states = input["states"].as_string_vec();
    let symbols = input["symbols"].as_string_vec();
    let observations: Vec<usize> = input["observations"].as_array().iter().map(|o| o.as_usize()).collect();
    let n = states.len();
    let rows: Vec<String> = states.clone();
    let mut columns = vec!["start".to_string()];
    for state in &states {
        columns.push(format!("to {}", &state[..1]));
    }
    for symbol in &symbols {
        columns.push(format!("shows {symbol}"));
    }
    let mut values = Vec::new();
    for s in 0..n {
        let mut row = vec![input["start"][s].clone()];
        for p in input["transition"][s].as_array() {
            row.push(p.clone());
        }
        for p in input["emission"][s].as_array() {
            row.push(p.clone());
        }
        values.push(Json::Array(row));
    }
    let seen: Vec<&str> = observations.iter().map(|&o| symbols[o].as_str()).collect();
    t.set("observations", seen.join(" "));
    let table = t.grid(
        "model",
        &Json::object(vec![
            ("values", Json::Array(values)),
            ("row_labels", Json::from(&rows)),
            ("col_labels", Json::from(&columns)),
        ]),
    );
    let steps: Vec<&str> = observations.iter().map(|&o| &symbols[o][..1]).collect();
    let alpha = t.table("forward", &rows, &steps);
    let beta = t.table("backward", &rows, &steps);
    let counts = t.table("expected counts", &rows, &columns);
    let chart = t.plot("training", &["log-likelihood"], "round", "log P(observations)");
    let mut model = Model { table, n, m: symbols.len() };
    let mut tables = Tables { alpha, beta, counts };
    baum_welch(&mut model, &mut tables, &chart, t, &observations, input["rounds"].as_i64(), input["shown"].as_i64());
}
