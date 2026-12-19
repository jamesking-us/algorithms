//! The agent loop: call the model, run the tools it asks for, append the results to the transcript, and
//! repeat until the model answers without a tool call or the harness stops the loop (a turn limit, or the
//! same call returning the same result several times in a row). The model here is a stand-in: a short
//! table of rules that looks only at the results of the last turn. A token is a word.

use algoviz::prelude::*;

const ROLE: usize = 0; // the columns of the transcript
const TOKENS: usize = 1;
const CONTEXT: usize = 2;
const HITS: usize = 0; // the columns of the files table
const READS: usize = 1;
const FIRED: usize = 0; // the column of the rules table

type Words = Vec<String>;

struct Rule {
    after: String,     // "user", or the tool whose result came last
    has: String,       // a word the last results must hold, or "" for any
    calls: Vec<Words>, // the tool calls to ask for; none means: answer
    answer: String,
}

#[allow(dead_code)]
struct Outcome {
    reason: String, // "answered", "max turns" or "doom loop"
    answer: String,
    turns: i64,
    messages: Vec<(String, String)>, // (role, content)
}

fn split(text: &str) -> Words {
    text.split_whitespace().map(str::to_string).collect()
}

fn join(words: &[String], separator: &str) -> String {
    words.join(separator)
}

/// The calls of one turn as text: "read a.txt; read b.txt".
fn show(calls: &[Words]) -> String {
    let parts: Words = calls.iter().map(|call| join(call, " ")).collect();
    join(&parts, "; ")
}

/// The value of a word of one to six digits, or none if it is anything else.
fn number(word: &str) -> Option<i64> {
    if word.is_empty() || word.len() > 6 {
        return None;
    }
    let mut value = 0;
    for ch in word.bytes() {
        if !ch.is_ascii_digit() {
            return None;
        }
        value = value * 10 + (ch - b'0') as i64;
    }
    Some(value)
}

/// Replace a placeholder: "$2" stands for the second word of the last results, "?" if there is none.
fn fill(word: &str, seen: &[String]) -> String {
    let bytes = word.as_bytes();
    if bytes.len() == 2 && bytes[0] == b'$' && (b'1'..=b'9').contains(&bytes[1]) {
        let k = (bytes[1] - b'1') as usize;
        return if k < seen.len() { seen[k].clone() } else { "?".to_string() };
    }
    word.to_string()
}

/// A rule as one line of text, for the rules table.
fn describe(rule: &Rule) -> String {
    let mut when = format!("after {}", rule.after);
    if !rule.has.is_empty() {
        when += &format!(" with {}", rule.has);
    }
    if rule.calls.is_empty() {
        return format!("{when}: answer {}", rule.answer);
    }
    format!("{when}: {}", show(&rule.calls))
}

/// The stand-in for a language model: the number of the first rule that fits what came last, or none.
/// `after` is "user" or the tool whose result came last, and `seen` the words of the last results.
fn scripted_model(rules: &[Rule], after: &str, seen: &[String]) -> Option<usize> {
    rules.iter().position(|rule| rule.after == after && (rule.has.is_empty() || seen.contains(&rule.has)))
}

fn file_labels(names: &[String], contents: &[String]) -> Vec<String> {
    names.iter().zip(contents).map(|(name, content)| format!("{name}: {content}")).collect()
}

/// A few named files, and the tools that work on them.
struct Environment {
    names: Words,
    contents: Words,
    table: TracedGrid,
}

impl Environment {
    fn new(t: &Tracer, names: &[String], contents: &[String]) -> Environment {
        let table = t.table("files", &file_labels(names, contents), &["hits", "reads"]);
        Environment { names: names.to_vec(), contents: contents.to_vec(), table }
    }

    /// Execute one tool call and return its result as text.
    fn run_tool(&mut self, call: &[String]) -> String {
        let tool = call[0].as_str();
        let files = self.names.len();
        if tool == "search" && call.len() == 2 {
            // the names of the files that hold the word
            let mut found = Vec::new();
            for f in 0..files {
                let words = split(&self.contents[f]);
                if words.contains(&call[1]) {
                    self.table.set(f, HITS, self.table.value(f, HITS) + 1);
                    found.push(self.names[f].clone());
                }
            }
            return if found.is_empty() { "no match".to_string() } else { join(&found, " ") };
        }
        if tool == "read" && call.len() == 2 {
            // the whole of one file
            for f in 0..files {
                if self.names[f] == call[1] {
                    self.table.set(f, READS, self.table.value(f, READS) + 1);
                    return self.contents[f].clone();
                }
            }
            return "no such file".to_string();
        }
        if tool == "add" && call.len() == 3 {
            // the sum of two numbers
            return match (number(&call[1]), number(&call[2])) {
                (Some(a), Some(b)) => (a + b).to_string(),
                _ => "not a number".to_string(),
            };
        }
        "no such tool".to_string()
    }
}

/// Every message so far, in order. The whole of it is the context of the next model call.
struct Transcript {
    t: Tracer,
    table: TracedGrid,
    messages: Vec<(String, String)>,
    context: i64, // tokens in the transcript
}

impl Transcript {
    fn new(t: &Tracer) -> Transcript {
        let table = t.table("transcript", NO_LABELS, &["role", "tokens", "context"]);
        Transcript { t: t.clone(), table, messages: Vec::new(), context: 0 }
    }

    /// Append a message and return its row.
    fn add(&mut self, role: &str, content: &str) -> usize {
        self.messages.push((role.to_string(), content.to_string()));
        let row = self.table.add_labelled_row(&format!("{}: {content}", self.messages.len()));
        self.table.set_text(row, ROLE, role);
        self.table.mark(
            row,
            ROLE,
            if role == "user" {
                "target"
            } else if role == "model" {
                "active"
            } else {
                "visited"
            },
        );
        let tokens = split(content).len() as i64;
        self.table.set(row, TOKENS, tokens);
        self.context += tokens;
        self.table.set(row, CONTEXT, self.context);
        self.t.set("context tokens", self.context);
        row
    }

    fn mark(&self, row: usize, state: &str) {
        self.table.mark(row, ROLE, state);
    }
}

/// Run the loop on one task. The outcome says why it stopped, the answer ("" if there is none), the
/// number of turns, and the transcript.
fn agent_loop(
    t: &Tracer,
    task: &str,
    names: &[String],
    contents: &[String],
    rules: &[Rule],
    max_turns: i64,
    repeat_limit: i64,
) -> Outcome {
    let mut env = Environment::new(t, names, contents);
    let descriptions: Vec<String> = rules.iter().map(describe).collect();
    let mut rule_table = t.table("rules", &descriptions, &["fired"]);
    let mut transcript = Transcript::new(t);
    transcript.add("user", task);
    let mut after = "user".to_string(); // what the model is answering: the user, or the tool whose result came last
    let mut seen = split(task); // the words of the last results
    let mut turns = 0;
    let mut read = 0; // tokens the model has read over all its calls
    let mut previous = String::new(); // the calls and results of the turn before
    let mut repeats = 0;
    loop {
        if turns == max_turns {
            t.note(format!("The turn limit of {max_turns} is reached: the harness stops the loop without an answer"));
            return Outcome {
                reason: "max turns".to_string(),
                answer: String::new(),
                turns,
                messages: transcript.messages,
            };
        }
        turns += 1;
        t.set("turn", turns);
        read += transcript.context; // every call reads the whole transcript again
        t.set("tokens read", read);
        let k = scripted_model(rules, &after, &seen);
        if let Some(k) = k {
            rule_table.set(k, FIRED, rule_table.value(k, FIRED) + 1);
        }
        if k.is_none_or(|k| rules[k].calls.is_empty()) {
            // no tool call: this is the answer, and the loop ends
            let mut answer = "I do not know".to_string();
            if let Some(k) = k {
                let words: Words = split(&rules[k].answer).iter().map(|word| fill(word, &seen)).collect();
                answer = join(&words, " ");
            }
            let row = transcript.add("model", &answer);
            transcript.mark(row, "done");
            return Outcome { reason: "answered".to_string(), answer, turns, messages: transcript.messages };
        }
        let k = k.expect("a rule with calls");
        let calls: Vec<Words> =
            rules[k].calls.iter().map(|call| call.iter().map(|word| fill(word, &seen)).collect()).collect();
        transcript.add("model", &show(&calls));
        if calls.len() > 1 {
            t.note(format!(
                "One turn asks for {} tool calls that do not depend on each other: the harness may run them at the \
                 same time",
                calls.len()
            ));
        }
        let mut results = Vec::new();
        let mut row = 0;
        for call in &calls {
            let result = env.run_tool(call);
            row = transcript.add("tool", &result);
            results.push(result);
        }
        let outcome = format!("{} => {}", show(&calls), join(&results, "; "));
        repeats = if outcome == previous { repeats + 1 } else { 1 };
        previous = outcome;
        if repeats == repeat_limit {
            transcript.mark(row, "rejected");
            t.note(format!(
                "The same call has returned the same result {repeats} times in a row: the repeat detector stops the loop"
            ));
            return Outcome {
                reason: "doom loop".to_string(),
                answer: String::new(),
                turns,
                messages: transcript.messages,
            };
        }
        after = calls[calls.len() - 1][0].clone();
        seen = split(&join(&results, " "));
    }
}

pub fn run(input: &Json, t: &Tracer) {
    t.legend("target", "User");
    t.legend("active", "Model");
    t.legend("visited", "Tool result");
    t.legend("done", "Final answer");
    t.legend("rejected", "Loop stopped");
    let mut names = Vec::new();
    let mut contents = Vec::new();
    for file in input["files"].as_array() {
        names.push(file[0].as_str().to_string());
        contents.push(file[1].as_str().to_string());
    }
    let mut rules = Vec::new();
    for item in input["rules"].as_array() {
        let calls = item["calls"].as_array().iter().map(Json::as_string_vec).collect();
        rules.push(Rule {
            after: item["after"].as_str().to_string(),
            has: item["has"].as_str().to_string(),
            calls,
            answer: item["answer"].as_str().to_string(),
        });
    }
    agent_loop(
        t,
        input["task"].as_str(),
        &names,
        &contents,
        &rules,
        input["max_turns"].as_i64(),
        input["repeat_limit"].as_i64(),
    );
}
