//! Context compaction: a conversation fills a context window one turn at a time. Nothing is done
//! until the window overflows and the oldest turns fall out; or, past a threshold, the old turns are
//! replaced by a short summary; or only the stale tool results are cleared (context editing).
//!
//! No language model runs here. The summary is a stand-in: `scripted_summary` keeps the turns the
//! script flags as decisions, one short line each, and forgets the rest.

use algoviz::prelude::*;

struct Turn {
    kind: String,
    tokens: i64,
    is_decision: bool,
    decision: String,
}

/// Stand-in for a model writing a summary: one line of `line_tokens` tokens per decision kept.
fn scripted_summary(decisions: &[usize], line_tokens: i64) -> i64 {
    line_tokens * decisions.len() as i64
}

/// What the model would be sent: one slot per turn, holding the tokens that turn still costs.
struct Context {
    turns: Vec<Turn>,
    window: i64,    // the most tokens the model can be sent
    threshold: i64, // compact when the context passes this
    held: Vec<i64>, // tokens each slot holds now
    total: i64,
    lost: i64, // decisions no longer anywhere in the context
    t: Tracer,
    keep_recent: i64, // the newest turns are never compacted
    line_tokens: i64,
    placeholder: i64, // what a cleared tool result still costs
    slots: TracedArray,
    remembers: Vec<Vec<usize>>, // the decisions each slot still carries
    oldest: i64,                // every slot before this one is empty
    folded: i64,                // the last slot a summary has replaced
}

impl Context {
    fn new(input: &Json, t: &Tracer) -> Context {
        let mut context = Context {
            turns: Vec::new(),
            window: input["window"].as_i64(),
            threshold: input["threshold"].as_i64(),
            held: Vec::new(),
            total: 0,
            lost: 0,
            t: t.clone(),
            keep_recent: input["keep_recent"].as_i64(),
            line_tokens: input["summary_line_tokens"].as_i64(),
            placeholder: input["placeholder_tokens"].as_i64(),
            slots: t.array("context", vec![0; input["turns"].len()]),
            remembers: Vec::new(),
            oldest: 0,
            folded: -1,
        };
        for item in input["turns"].as_array() {
            let is_decision = item.contains("decision");
            context.turns.push(Turn {
                kind: item["kind"].as_str().to_string(),
                tokens: item["tokens"].as_i64(),
                is_decision,
                decision: if is_decision { item["decision"].as_str().to_string() } else { String::new() },
            });
        }
        context.slots.extent(0, context.turns.len());
        context.held = vec![0; context.turns.len()];
        context.remembers = vec![Vec::new(); context.turns.len()];
        context
    }

    /// Turn i joins the context.
    fn add(&mut self, i: usize) {
        let turn = &self.turns[i];
        self.held[i] = turn.tokens;
        self.total += turn.tokens;
        self.slots.set(i, turn.tokens);
        if turn.is_decision {
            self.remembers[i] = vec![i];
            self.slots.mark(i, "done");
        } else if turn.kind == "tool" {
            self.slots.mark(i, "visited");
        }
    }

    /// Replace everything older than the last `keep_recent` turns by one summary block.
    fn summarise(&mut self, i: i64) -> bool {
        let cut = i - self.keep_recent; // the last slot to fold into the summary
        if cut <= self.folded {
            return false;
        }
        let before = self.total;
        let mut decisions = Vec::new();
        for j in self.oldest..=cut {
            let carried = std::mem::take(&mut self.remembers[j as usize]);
            decisions.extend(carried);
            if self.held[j as usize] > 0 {
                self.empty(j, 0);
            }
        }
        let size = scripted_summary(&decisions, self.line_tokens);
        if size > 0 {
            self.held[cut as usize] = size;
            self.total += size;
            self.remembers[cut as usize] = decisions;
            self.slots.set(cut, size);
            self.slots.mark(cut, "target");
        }
        self.oldest = cut;
        self.folded = cut;
        self.t.note(format!(
            "Over the threshold at {} tokens: everything up to turn {} is replaced by a summary block of {} tokens. Context is now {}",
            before, cut, size, self.total
        ));
        true
    }

    /// Context editing: cut every tool result older than the last `keep_recent` turns down to a placeholder.
    fn clear_tool_results(&mut self, i: i64) -> bool {
        let before = self.total;
        for j in self.oldest..=i - self.keep_recent {
            if self.turns[j as usize].kind == "tool" && self.held[j as usize] > self.placeholder {
                self.empty(j, self.placeholder);
                self.forget(j);
            }
        }
        if self.total == before {
            return false;
        }
        self.t.note(format!(
            "Over the threshold at {} tokens: old tool results are cleared, the conversation stays. Context is now {}",
            before, self.total
        ));
        true
    }

    /// The window is full: the oldest slots fall out until the rest fits.
    fn truncate(&mut self, i: i64) -> bool {
        if self.total <= self.window {
            return false;
        }
        let before = self.total;
        while self.total > self.window && self.oldest < i {
            if self.held[self.oldest as usize] > 0 {
                self.empty(self.oldest, 0);
            }
            self.forget(self.oldest);
            self.oldest += 1;
        }
        self.t.note(format!(
            "{} tokens do not fit the window of {}: the oldest turns are dropped. Context is now {}",
            before, self.window, self.total
        ));
        true
    }

    /// Cut slot j down to `keep` tokens.
    fn empty(&mut self, j: i64, keep: i64) {
        self.total -= self.held[j as usize] - keep;
        self.held[j as usize] = keep;
        self.slots.set(j, keep);
        self.slots.mark(j, "rejected");
    }

    /// The decisions slot j carried are gone from the context.
    fn forget(&mut self, j: i64) {
        for &d in &self.remembers[j as usize] {
            self.lost += 1;
            self.t.note(format!("Lost with turn {}: \"{}\"", d, self.turns[d].decision));
        }
        self.remembers[j as usize].clear();
    }
}

/// Play the scripted conversation through the context window with the input's strategy.
fn converse(input: &Json, t: &Tracer) {
    let strategy = input["strategy"].as_str();
    let mut context = Context::new(input, t);
    let mut series = vec!["context", "window"];
    if strategy != "none" {
        series = vec!["context", "threshold", "window"];
    }
    let chart = t.plot("context size", &series, "turn", "tokens");
    let mut decisions = 0;
    for i in 0..context.turns.len() {
        context.add(i);
        let is_decision = context.turns[i].is_decision;
        if is_decision {
            decisions += 1;
        }
        chart.add("context", i, context.total);
        if strategy != "none" {
            chart.add("threshold", i, context.threshold);
        }
        chart.add("window", i, context.window);
        let mut changed = false;
        if strategy == "summarise" && context.total > context.threshold {
            changed = context.summarise(i as i64);
        } else if strategy == "clear-tool-results" && context.total > context.threshold {
            changed = context.clear_tool_results(i as i64);
        }
        if context.truncate(i as i64) {
            changed = true;
        }
        if changed {
            chart.add("context", i as f64 + 0.5, context.total);
        }
        t.set("context tokens", context.total);
        if is_decision || changed {
            t.set("decisions kept", format!("{} of {}", decisions - context.lost, decisions));
        }
    }
}

pub fn run(input: &Json, t: &Tracer) {
    t.legend("visited", "Tool result");
    t.legend("done", "Decision");
    t.legend("target", "Summary");
    t.legend("rejected", "Cleared or dropped");
    converse(input, t);
}
