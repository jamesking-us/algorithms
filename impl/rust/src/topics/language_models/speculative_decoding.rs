//! Speculative decoding: a small draft model guesses the next k tokens, the large target model checks
//! all of them in one pass and keeps the longest run it agrees with, then adds one token of its own.
//! The text is exactly what the target would have written alone, in fewer target passes when the
//! draft guesses well.
//!
//! Both models are scripted stand-ins: each is a table from the last few tokens to the next one.

use std::collections::HashMap;

use algoviz::prelude::*;

const END: &str = "<end>";
const TARGET_ORDER: usize = 4; // the target looks at up to this many tokens back
const DRAFT_ORDER: usize = 1; // the draft only at the last one

type Table = HashMap<String, String>;

struct Outcome {
    text: Vec<String>,
    target_passes: i64,
    draft_passes: i64,
}

/// The next token after `context`: the entry for its longest listed ending, at most `order` tokens long.
fn scripted_model(table: &Table, order: usize, context: &[String]) -> String {
    let size = context.len();
    for length in (1..=order.min(size)).rev() {
        let key = context[size - length..].join(" ");
        if let Some(found) = table.get(&key) {
            return found.clone();
        }
    }
    END.to_string()
}

/// What the target writes by itself: one pass per token.
fn plain_decoding(target: &Table, prompt: &[String], limit: usize) -> Vec<String> {
    let mut text = prompt.to_vec();
    while text.len() - prompt.len() < limit {
        let token = scripted_model(target, TARGET_ORDER, &text);
        if token == END {
            break;
        }
        text.push(token);
    }
    text[prompt.len()..].to_vec()
}

/// The two tables and the chart a decoding run draws on.
struct Views<'a> {
    rounds: &'a mut TracedGrid,
    output: &'a mut TracedGrid,
    chart: &'a TracedPlot,
}

/// Write up to `limit` tokens after the prompt. Returns the tokens, the target passes and the draft passes.
#[allow(clippy::too_many_arguments)]
fn speculative_decoding(
    target: &Table,
    draft: &Table,
    prompt: &[String],
    k: usize,
    limit: usize,
    target_cost: i64,
    draft_cost: i64,
    views: Views,
    t: &Tracer,
) -> Outcome {
    let Views { rounds, output, chart } = views;
    let mut text = prompt.to_vec();
    let mut written = 0;
    let mut target_passes = 0;
    let mut draft_passes = 0;
    let mut wasted = 0;
    let mut finished = false;
    while written < limit && !finished {
        // The draft model writes k tokens, one cheap pass each.
        let mut guesses: Vec<String> = Vec::new();
        let mut ahead = text.clone(); // the text with the guesses so far
        let row = rounds.add_labelled_row(&format!("draft {}", target_passes + 1));
        while guesses.len() < k {
            let guess = scripted_model(draft, DRAFT_ORDER, &ahead);
            draft_passes += 1;
            if guess == END {
                break; // the draft has nothing to propose; whether the text ends here is for the target to say
            }
            guesses.push(guess.clone());
            ahead.push(guess.clone());
            rounds.set_text(row, guesses.len() - 1, &guess);
        }
        t.set("draft passes", draft_passes);

        // One target pass gives the target's own choice after the text and after each guess.
        let count = guesses.len();
        let mut choices = Vec::new();
        let mut context = text.clone();
        for i in 0..=count {
            choices.push(scripted_model(target, TARGET_ORDER, &context));
            if i < count {
                context.push(guesses[i].clone());
            }
        }
        target_passes += 1;
        t.set("target passes", target_passes);
        let check = rounds.add_labelled_row(&format!("target {target_passes}"));
        let mut accepted = 0;
        while accepted < count && guesses[accepted] == choices[accepted] {
            rounds.set_text(check, accepted, &choices[accepted]);
            rounds.mark(row, accepted, "done");
            accepted += 1;
        }
        for i in accepted..count {
            rounds.mark(row, i, "rejected");
        }
        wasted += count - accepted;
        rounds.set_text(check, accepted, &choices[accepted]);
        rounds.mark(check, accepted, "target");

        // Keep the agreed guesses, then the target's own token: a correction, or one more token for free.
        for i in 0..=accepted {
            let token = if i < accepted { &guesses[i] } else { &choices[accepted] };
            if token == END || written == limit {
                finished = true;
                break;
            }
            text.push(token.clone());
            output.set_text(0, written, token);
            output.mark(0, written, if i < accepted { "done" } else { "target" });
            written += 1;
        }
        t.set("tokens written", written);
        t.set("guesses thrown away", wasted);
        chart.add("plain decoding", written, written);
        chart.add("speculative", written, target_passes);
    }
    t.set("cost", target_passes * target_cost + draft_passes * draft_cost);
    Outcome { text: text[prompt.len()..].to_vec(), target_passes, draft_passes }
}

fn table_of(spec: &Json) -> Table {
    let mut table = Table::new();
    for (key, value) in spec.as_object() {
        table.insert(key.clone(), value.as_str().to_string());
    }
    table
}

fn numbered(count: usize) -> Vec<String> {
    (0..count).map(|i| (i + 1).to_string()).collect()
}

pub fn run(input: &Json, t: &Tracer) {
    t.legend("done", "Guess the target agrees with");
    t.legend("rejected", "Guess thrown away");
    t.legend("target", "The target's own token");
    let prompt: Vec<String> = input["prompt"].as_str().split_whitespace().map(|w| w.to_string()).collect();
    let k = input["k"].as_usize();
    let limit = input["max_tokens"].as_usize();
    let target_cost = input["costs"]["target"].as_i64();
    let draft_cost = input["costs"]["draft"].as_i64();
    let target = table_of(&input["target"]);
    let draft = table_of(&input["draft"]);
    let mut rounds = t.table("rounds", NO_LABELS, &numbered(k + 1));
    let mut output = t.table("output", &["token"], &numbered(limit));
    let chart = t.plot("target passes", &["plain decoding", "speculative"], "tokens written", "target passes");
    t.set("k", k);
    let views = Views { rounds: &mut rounds, output: &mut output, chart: &chart };
    let outcome = speculative_decoding(&target, &draft, &prompt, k, limit, target_cost, draft_cost, views, t);
    let plain = plain_decoding(&target, &prompt, limit);
    // Plain decoding also needs the pass that says "stop here" when the text ends before the limit.
    let plain_passes = plain.len() as i64 + if plain.len() < limit { 1 } else { 0 };
    t.set("cost of plain decoding", plain_passes * target_cost);
    let same = if outcome.text == plain { "The same text as" } else { "A different text from" };
    t.note(format!(
        "{} plain decoding. Target passes: {} instead of {}. Draft passes: {}",
        same, outcome.target_passes, plain_passes, outcome.draft_passes
    ));
}
