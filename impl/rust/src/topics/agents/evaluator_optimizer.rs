//! Evaluator-optimizer loop: a generator proposes a draft, an evaluator checks it against a list of
//! concrete rules and reports the first failures, the generator repairs what the report names, and the
//! two go round until nothing fails or the round limit is reached. The evaluator here is real code; the
//! generator is a stand-in for a model, with one fixed repair for each kind of rule.

use algoviz::prelude::*;

struct Rule {
    kind: String, // "min", "max", "digit", "upper", "nospace", "ends" or "without"
    n: usize,     // the length, for "min" and "max"
    ch: String,   // the character, for "ends" and "without"
}

/// A rule in words, as a column heading.
fn rule_name(rule: &Rule) -> String {
    match rule.kind.as_str() {
        "min" => format!("length >= {}", rule.n),
        "max" => format!("length <= {}", rule.n),
        "digit" => "has a digit".to_string(),
        "upper" => "starts with a capital".to_string(),
        "nospace" => "no spaces".to_string(),
        "ends" => format!("ends with {}", rule.ch),
        _ => format!("no {}", rule.ch), // "without"
    }
}

/// Does the text satisfy one rule? This is the grader: ordinary code with a yes or no answer.
fn passes(rule: &Rule, text: &str) -> bool {
    let bytes = text.as_bytes();
    let length = bytes.len();
    match rule.kind.as_str() {
        "min" => length >= rule.n,
        "max" => length <= rule.n,
        "digit" => bytes.iter().any(u8::is_ascii_digit),
        "upper" => length > 0 && bytes[0].is_ascii_uppercase(),
        "nospace" => !text.contains(' '),
        "ends" => length > 0 && text[length - 1..] == rule.ch,
        _ => !text.contains(rule.ch.as_str()), // "without"
    }
}

/// The stand-in for the generator: change the draft so that it satisfies the one rule named, with no
/// regard for any other rule.
fn scripted_repair(draft: &mut TracedText, rule: &Rule) {
    match rule.kind.as_str() {
        "min" => {
            if draft.size() < rule.n {
                draft.append(&"x".repeat(rule.n - draft.size()));
            }
        }
        "max" => {
            if draft.size() > rule.n {
                draft.remove(rule.n, draft.size() - rule.n);
            }
        }
        "digit" => draft.append("7"),
        "upper" => {
            if draft.size() > 0 && draft.peek(0).is_ascii_lowercase() {
                draft.set(0, (draft.peek(0) as u8 - 32) as char);
            } else {
                draft.insert(0, "A");
            }
        }
        "nospace" => {
            for i in 0..draft.size() {
                if draft.peek(i) == ' ' {
                    draft.set(i, '-');
                }
            }
        }
        "ends" => draft.append(&rule.ch),
        _ => {
            // "without"
            for i in (0..draft.size()).rev() {
                if draft.peek(i).to_string() == rule.ch {
                    draft.remove(i, 1);
                }
            }
        }
    }
}

/// Check the text against the first `checked` rules, in order, stopping at the `limit`-th failure. Return
/// the numbers of the rules that failed: the feedback.
fn evaluate(
    checks: &mut TracedGrid,
    row: usize,
    text: &str,
    rules: &[Rule],
    checked: usize,
    limit: usize,
) -> Vec<usize> {
    let mut failures = Vec::new();
    for (k, rule) in rules.iter().enumerate().take(checked) {
        if passes(rule, text) {
            checks.set_text(row, k, "ok");
            checks.mark(row, k, "done");
        } else {
            checks.set_text(row, k, "no");
            checks.mark(row, k, "rejected");
            failures.push(k);
            if failures.len() == limit {
                break;
            }
        }
    }
    failures
}

/// Run the loop on the draft. The evaluator looks at the first `checked` rules only and reports at most
/// `feedback_limit` failures a round. Return whether the evaluator accepted, and the rounds used.
fn refine(
    draft: &mut TracedText,
    checks: &mut TracedGrid,
    t: &Tracer,
    rules: &[Rule],
    checked: usize,
    limits: (usize, i64),
) -> (bool, i64) {
    let (feedback_limit, max_rounds) = limits;
    let mut rounds = 0;
    loop {
        rounds += 1;
        t.set("round", rounds);
        let row = checks.add_labelled_row(&format!("round {rounds}: {}", draft.as_str()));
        let text = draft.as_str().to_string();
        let failures = evaluate(checks, row, &text, rules, checked, feedback_limit);
        if failures.is_empty() {
            return (true, rounds);
        }
        if rounds == max_rounds {
            return (false, rounds);
        }
        for k in failures {
            scripted_repair(draft, &rules[k]);
        }
    }
}

pub fn run(input: &Json, t: &Tracer) {
    t.legend("done", "Passes");
    t.legend("rejected", "Fails");
    let mut rules = Vec::new();
    let mut names = Vec::new();
    for rule in input["rules"].as_array() {
        rules.push(Rule {
            kind: rule["kind"].as_str().to_string(),
            n: rule["n"].as_usize(),
            ch: rule["ch"].as_str().to_string(),
        });
        names.push(rule_name(&rules[rules.len() - 1]));
    }
    let count = rules.len();
    let checked = input["checked"].as_usize();
    let mut draft = t.text("draft", input["draft"].as_str());
    let mut checks = t.table("checks", NO_LABELS, &names);
    let result = refine(
        &mut draft,
        &mut checks,
        t,
        &rules,
        checked,
        (input["feedback_limit"].as_usize(), input["max_rounds"].as_i64()),
    );
    if result.0 {
        t.note(format!(
            "Round {}: the evaluator finds nothing wrong, and the loop ends with the draft accepted",
            result.1
        ));
    } else {
        t.note(format!("Round {} is the last one allowed: the loop stops with the draft still failing", result.1));
    }
    // An audit against every acceptance criterion, whatever the evaluator looked at.
    let row = checks.add_labelled_row(&format!("audit: {}", draft.as_str()));
    let text = draft.as_str().to_string();
    let missed = evaluate(&mut checks, row, &text, &rules, count, count);
    if result.0 && !missed.is_empty() {
        t.note(format!(
            "The evaluator looked at only {checked} of the {count} acceptance criteria: the draft it accepted fails \
             {} of the others",
            missed.len()
        ));
    }
}
