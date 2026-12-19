//! A state-space layer: a fixed-size state updated once per token by a linear recurrence, h = a*h + b*u, where
//! a says how much of the old state is kept and b how much of the token's input u is written. With a and b fixed,
//! every channel forgets at its own steady rate whatever arrives. In the selective version a and b are computed
//! from the token itself through gates, so a marked token can be written and then kept, and another token can wipe
//! the state. The task is scripted: remember the value of the token marked with a star and give it at the "?".
//! Causal attention over the same tokens is run for comparison: it finds the value too, but it keeps every token
//! and reads all of them for every new one, while the state's work per token never grows.
//!
//! The channels, gate weights and attention scores are set by hand in the input: the recurrence and the gates
//! are the real mechanism, at toy size.

use algoviz::prelude::*;

const KEEP: usize = 0; // the columns of the state table
const WRITE: usize = 1;
const STATE: usize = 2;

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

/// A token: a digit, a starred digit to remember ("*7"), a wipe ("x") or the question ("?").
struct Token {
    text: String,
    star: bool,
    wipe: bool,
    query: bool,
    value: i64,
}

impl Token {
    fn new(word: &str) -> Token {
        let star = word.starts_with('*');
        let wipe = word == "x";
        let query = word == "?";
        let value = if star {
            word[1..].parse().expect("not a number")
        } else if wipe || query {
            0
        } else {
            word.parse().expect("not a number")
        };
        Token { text: word.to_string(), star, wipe, query, value }
    }
}

/// A gate between 0 and 1: the sigmoid of a bias plus a weight for each feature the token has.
fn gate(weights: &[f64], token: &Token) -> f64 {
    let mut total = weights[0];
    if token.star {
        total += weights[1];
    }
    if token.wipe {
        total += weights[2];
    }
    fmath::sigmoid(total)
}

/// What the question asks for: the value of the last starred token, or 0 if a wipe came after it.
fn recall_target(tokens: &[Token]) -> i64 {
    let mut target = 0;
    for token in tokens {
        if token.star {
            target = token.value;
        }
        if token.wipe {
            target = 0;
        }
    }
    target
}

/// Causal attention from position `upto` over every position up to it: the score of a starred token is
/// `star_score`, of any other 0; the answer is the softmax-weighted sum of the values.
fn attend(tokens: &[Token], upto: usize, star_score: f64) -> f64 {
    let mut top = 0.0;
    for token in &tokens[..=upto] {
        if token.star {
            top = star_score;
        }
    }
    let mut total = 0.0;
    let mut mixed = 0.0;
    for token in &tokens[..=upto] {
        let weight = fmath::exp((if token.star { star_score } else { 0.0 }) - top);
        total += weight;
        mixed += weight * token.value as f64;
    }
    mixed / total
}

/// Fixed channels, each h = a*h + b*u with constant a and b, and optionally one selective channel whose
/// a and b are gates computed from each token. The input u of every channel is the value of a starred token
/// and 0 for any other: the projection that a real layer would learn, set by hand here.
struct StateSpace {
    decays: Vec<f64>,
    selective: bool,
    keep: Vec<f64>,
    write: Vec<f64>,
    names: Vec<String>,
    table: TracedGrid,
    h: Vec<f64>,
    keep_mark: &'static str, // the marks the selective channel's gates show
    write_mark: &'static str,
}

impl StateSpace {
    fn new(t: &Tracer, decays: Vec<f64>, selective: bool, keep: Vec<f64>, write: Vec<f64>) -> StateSpace {
        let names = Self::names_of(&decays, selective);
        let mut table = t.table("state", &names, &["keep a", "write b", "h"]);
        let h = vec![0.0; names.len()];
        for (c, &decay) in decays.iter().enumerate() {
            table.set_real(c, KEEP, decay);
            table.set_real(c, WRITE, 1.0);
            table.set_real(c, STATE, 0.0);
        }
        if selective {
            table.set_real(decays.len(), STATE, 0.0);
        }
        StateSpace { decays, selective, keep, write, names, table, h, keep_mark: "idle", write_mark: "idle" }
    }

    /// Update every channel with one token.
    fn step(&mut self, token: &Token) {
        let u = if token.star { token.value as f64 } else { 0.0 };
        for c in 0..self.decays.len() {
            self.h[c] = self.decays[c] * self.h[c] + u;
            self.table.set_real(c, STATE, self.h[c]);
        }
        if self.selective {
            let c = self.decays.len();
            let a = gate(&self.keep, token);
            let b = gate(&self.write, token);
            self.h[c] = a * self.h[c] + b * token.value as f64;
            self.table.set_real(c, KEEP, a);
            self.table.set_real(c, WRITE, b);
            self.table.set_real(c, STATE, self.h[c]);
            let keep_mark = if a < 0.5 { "rejected" } else { "idle" }; // a closed keep gate forgets
            let write_mark = if b > 0.5 { "active" } else { "idle" }; // an open write gate stores the token
            if keep_mark != self.keep_mark {
                self.table.mark(c, KEEP, keep_mark);
                self.keep_mark = keep_mark;
            }
            if write_mark != self.write_mark {
                self.table.mark(c, WRITE, write_mark);
                self.write_mark = write_mark;
            }
        }
    }

    fn names_of(decays: &[f64], selective: bool) -> Vec<String> {
        let mut names: Vec<String> = decays.iter().map(|&a| format!("a={}", decimal(a))).collect();
        if selective {
            names.push("selective".to_string());
        }
        names
    }
}

pub fn run(input: &Json, t: &Tracer) {
    t.legend("target", "Marked to remember");
    t.legend("rejected", "Wipe / forget");
    t.legend("active", "Write");
    let tokens: Vec<Token> = input["tokens"].as_str().split_whitespace().map(Token::new).collect();
    let n = tokens.len();
    let values: Vec<i64> = tokens.iter().map(|token| token.value).collect();
    let labels: Vec<&str> = tokens.iter().map(|token| token.text.as_str()).collect();
    let strip = t.labelled_array("tokens", values, &labels);
    for (i, token) in tokens.iter().enumerate() {
        if token.star {
            strip.mark(i, "target");
        }
        if token.wipe {
            strip.mark(i, "rejected");
        }
    }
    let mut model = StateSpace::new(
        t,
        input["decays"].as_f64_vec(),
        input["selective"].as_bool(),
        input["keep_gate"].as_f64_vec(),
        input["write_gate"].as_f64_vec(),
    );
    let names = model.names.clone();
    let memory = t.plot("memory", &names, "token", "state h");
    let cost = if input["show_cost"].as_bool() {
        Some(t.plot("work per token", &["state", "attention"], "token", "multiply-adds"))
    } else {
        None
    };
    let state_work = 2 * names.len(); // each channel: one multiply for a*h, one for b*u
    for (i, token) in tokens.iter().enumerate() {
        strip.pointer("t", i);
        if token.query {
            break;
        }
        model.step(token);
        for (c, name) in names.iter().enumerate() {
            memory.add(name, i + 1, model.h[c]);
        }
        if token.star || token.wipe {
            memory.reference("to recall", token.value);
        }
        if let Some(cost) = &cost {
            cost.add("state", i + 1, state_work);
            cost.add("attention", i + 1, 2 * (i + 1)); // a score and a weighted value for every token so far
        }
    }
    let end = if tokens[n - 1].query { n - 1 } else { n };
    strip.pointer("t", -1);
    let expected = recall_target(&tokens);
    for (c, name) in names.iter().enumerate() {
        let answer = model.h[c];
        let right = (answer - expected as f64).abs() < 0.5;
        model.table.mark(c, STATE, if right { "done" } else { "rejected" });
        t.note(format!(
            "{name} answers {}: {}, the value to recall is {expected}",
            decimal(answer),
            if right { "right" } else { "wrong" }
        ));
    }
    if input["attention"].as_bool() {
        let answer = attend(&tokens, end - 1, input["star_score"].as_f64());
        let right = (answer - expected as f64).abs() < 0.5;
        t.note(format!(
            "Attention over all {end} tokens answers {}: {}. It kept {end} keys and values; the state kept {} number(s)",
            decimal(answer),
            if right { "right" } else { "wrong" },
            names.len()
        ));
    }
}
