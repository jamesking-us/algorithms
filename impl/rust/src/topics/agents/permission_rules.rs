//! Permission rules: before an agent's tool call runs, a list of allow, ask and deny rules decides
//! what happens to it. A rule names a tool and a pattern for the call's argument. Deny rules are tried
//! first, then ask rules, then allow rules, so a deny always wins; a call that no rule matches gets
//! the permission mode's default.
//!
//! No language model runs here: the tool calls are scripted, where a real agent's model would choose them.

use algoviz::prelude::*;

struct Rule {
    effect: String,
    tool: String,
    pattern: String,
}

struct Call {
    tool: String,
    arg: String,
    note: String, // a scripted remark, or empty
}

#[allow(dead_code)]
struct Decision {
    effect: String,
    rule: Option<usize>, // the rule that decided, or none if the mode did
}

const PRECEDENCE: [&str; 3] = ["deny", "ask", "allow"]; // the strictest effect is tried first

/// The mark that shows an effect.
fn mark_of(effect: &str) -> &'static str {
    if effect == "deny" {
        return "rejected";
    }
    if effect == "ask" { "frontier" } else { "done" }
}

/// A pattern ending in * matches any argument that starts with the rest of it; any other pattern
/// must equal the argument.
fn pattern_matches(pattern: &str, argument: &str) -> bool {
    if let Some(prefix) = pattern.strip_suffix('*') {
        return argument.starts_with(prefix);
    }
    argument == pattern
}

/// Does the rule speak about this call? A rule for tool * is about every tool.
fn rule_matches(rule: &Rule, call: &Call) -> bool {
    (rule.tool == "*" || rule.tool == call.tool) && pattern_matches(&rule.pattern, &call.arg)
}

/// Return what happens to the call and the rule that decided.
fn decide(rules: &[Rule], mode: &str, call: &Call, c: usize, checks: &mut TracedGrid) -> Decision {
    for effect in PRECEDENCE {
        for (r, rule) in rules.iter().enumerate() {
            if rule.effect != effect {
                continue;
            }
            if rule_matches(rule, call) {
                checks.set_text(r, c, effect);
                checks.mark(r, c, mark_of(effect));
                return Decision { effect: effect.to_string(), rule: Some(r) };
            }
            checks.set_text(r, c, "no");
        }
    }
    let last = rules.len();
    checks.set_text(last, c, mode); // no rule matched: the mode's default
    checks.mark(last, c, mark_of(mode));
    Decision { effect: mode.to_string(), rule: None }
}

/// Decide every call in turn. Return each decision with the rule that made it.
fn evaluate(rules: &[Rule], mode: &str, calls: &[Call], t: &Tracer) -> Vec<Decision> {
    let mut row_labels: Vec<String> =
        rules.iter().map(|rule| format!("{} {}({})", rule.effect, rule.tool, rule.pattern)).collect();
    row_labels.push(format!("no rule: {mode}"));
    let col_labels: Vec<String> = calls.iter().map(|call| format!("{}({})", call.tool, call.arg)).collect();
    let mut checks = t.table("rules", &row_labels, &col_labels);
    t.set("mode default", mode);
    let mut allowed = 0;
    let mut asked = 0;
    let mut denied = 0;
    let mut decisions = Vec::new();
    for (c, call) in calls.iter().enumerate() {
        t.set("call", col_labels[c].as_str());
        if !call.note.is_empty() {
            t.note(&call.note);
        }
        let decision = decide(rules, mode, call, c, &mut checks);
        if decision.effect == "allow" {
            allowed += 1;
            t.set("allowed", allowed);
        } else if decision.effect == "ask" {
            asked += 1;
            t.set("approvals asked", asked);
        } else {
            denied += 1;
            t.set("denied", denied);
        }
        decisions.push(decision);
    }
    decisions
}

pub fn run(input: &Json, t: &Tracer) {
    t.legend("done", "Allowed");
    t.legend("frontier", "Ask the user");
    t.legend("rejected", "Denied");
    let rules: Vec<Rule> = input["rules"]
        .as_array()
        .iter()
        .map(|item| Rule {
            effect: item["effect"].as_str().to_string(),
            tool: item["tool"].as_str().to_string(),
            pattern: item["pattern"].as_str().to_string(),
        })
        .collect();
    let calls: Vec<Call> = input["calls"]
        .as_array()
        .iter()
        .map(|item| Call {
            tool: item["tool"].as_str().to_string(),
            arg: item["arg"].as_str().to_string(),
            note: if item.contains("note") { item["note"].as_str().to_string() } else { String::new() },
        })
        .collect();
    evaluate(&rules, input["mode"].as_str(), &calls, t);
}
