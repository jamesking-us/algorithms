//! Prompt chaining: a fixed sequence of model calls, each working on the output of the one before, with a
//! check written in ordinary code (a gate) after every step. A failed gate stops the chain, so the later
//! steps are never paid for. The model calls here are stand-ins: simple rules on the words of the text.

use algoviz::prelude::*;

const IN: usize = 0; // the columns of the calls table
const OUT: usize = 1;
const GATE: usize = 2;

type Words = Vec<String>;

struct Step {
    op: String, // what the stand-in call does: "first", "upper", "append", "drop" or "swap"
    n: i64,
    text: String,
    to: String,
    gate: String, // the check after it: "max", "min", "has", "lacks" or "none"
    gate_n: i64,
    gate_word: String,
}

#[allow(dead_code)]
struct Outcome {
    stopped: usize, // the number of the step whose gate failed, 0 if none did
    output: String,
    tokens: i64,
}

fn split(text: &str) -> Words {
    text.split_whitespace().map(str::to_string).collect()
}

fn join(words: &[String]) -> String {
    words.join(" ")
}

fn contains(words: &[String], word: &str) -> bool {
    words.iter().any(|w| w == word)
}

/// The stand-in for one model call: apply the step's rule to the words of the text.
fn scripted_step(step: &Step, text: &str) -> String {
    let mut words = split(text);
    if step.op == "first" {
        // keep the first n words, as a crude summary
        if words.len() as i64 > step.n {
            words.truncate(step.n as usize);
        }
    } else if step.op == "upper" {
        // capitals, as a headline
        for word in &mut words {
            *word = word.to_ascii_uppercase();
        }
    } else if step.op == "append" {
        // add fixed words at the end
        words.extend(split(&step.text));
    } else if step.op == "drop" {
        // remove every copy of a word
        words.retain(|word| *word != step.text);
    } else if step.op == "swap" {
        // replace a word by another
        for word in &mut words {
            if *word == step.text {
                *word = step.to.clone();
            }
        }
    }
    join(&words)
}

/// The check after a step: plain code, not a model.
fn gate_passes(step: &Step, text: &str) -> bool {
    let words = split(text);
    let count = words.len() as i64;
    match step.gate.as_str() {
        "max" => count <= step.gate_n,
        "min" => count >= step.gate_n,
        "has" => contains(&words, &step.gate_word),
        "lacks" => !contains(&words, &step.gate_word),
        _ => true, // "none": no check
    }
}

/// A gate as a few words, to label the edge it guards.
fn gate_text(step: &Step) -> String {
    match step.gate.as_str() {
        "max" => format!("at most {} words", step.gate_n),
        "min" => format!("at least {} words", step.gate_n),
        "has" => format!("has {}", step.gate_word),
        "lacks" => format!("no {}", step.gate_word),
        _ => "no check".to_string(),
    }
}

/// Run the chain on the text in `data`. Node 0 of the graph is the input, node k the k-th step and the
/// last node the output. The outcome gives the step whose gate failed, the text at the end, and the
/// tokens used (words read plus words written, over the calls made).
fn prompt_chain(g: &TracedGraph, data: &mut TracedText, calls: &mut TracedGrid, t: &Tracer, steps: &[Step]) -> Outcome {
    let n = steps.len();
    for (k, step) in steps.iter().enumerate() {
        g.label_edge(k + 1, k + 2, &gate_text(step));
    }
    g.mark_node(0, "done");
    let mut tokens = 0;
    for (k, step) in steps.iter().enumerate() {
        let node = k + 1;
        g.mark_edge(node - 1, node, "path");
        g.mark_node(node, "active");
        let before = data.as_str().to_string();
        let after = scripted_step(step, &before);
        data.splice(0, before.len(), &after);
        let row = calls.add_labelled_row(g.label(node));
        let read = split(&before).len() as i64;
        let written = split(&after).len() as i64;
        calls.set(row, IN, read);
        calls.set(row, OUT, written);
        tokens += read + written;
        t.set("tokens used", tokens);
        if !gate_passes(step, &after) {
            calls.set_text(row, GATE, "fail");
            calls.mark(row, GATE, "rejected");
            g.mark_node(node, "rejected");
            g.mark_edge(node, node + 1, "rejected");
            let skipped = n - node;
            if skipped == 0 {
                t.note(format!("The gate after {} fails ({}): nothing is delivered", g.label(node), gate_text(step)));
            } else {
                t.note(format!(
                    "The gate after {} fails ({}): the chain stops, and the {skipped} later {} never called",
                    g.label(node),
                    gate_text(step),
                    if skipped == 1 { "step is" } else { "steps are" }
                ));
            }
            return Outcome { stopped: node, output: after, tokens };
        }
        calls.set_text(row, GATE, "ok");
        calls.mark(row, GATE, "done");
        g.mark_node(node, "done");
    }
    g.mark_edge(n, n + 1, "path");
    g.mark_node(n + 1, "done");
    Outcome { stopped: 0, output: data.as_str().to_string(), tokens }
}

pub fn run(input: &Json, t: &Tracer) {
    t.legend("active", "Running");
    t.legend("done", "Passed");
    t.legend("rejected", "Stopped at the gate");
    t.legend("path", "Handed on");
    let g = t.graph("chain", &input["graph"]);
    let mut data = t.text("data", input["text"].as_str());
    let mut calls = t.table("calls", NO_LABELS, &["in", "out", "gate"]);
    let steps: Vec<Step> = input["steps"]
        .as_array()
        .iter()
        .map(|step| Step {
            op: step["op"].as_str().to_string(),
            n: step["n"].as_i64(),
            text: step["text"].as_str().to_string(),
            to: step["to"].as_str().to_string(),
            gate: step["gate"].as_str().to_string(),
            gate_n: step["gate_n"].as_i64(),
            gate_word: step["gate_word"].as_str().to_string(),
        })
        .collect();
    prompt_chain(&g, &mut data, &mut calls, t, &steps);
}
