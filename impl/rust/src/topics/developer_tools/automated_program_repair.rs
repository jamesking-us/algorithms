// Automated program repair by generate and validate: run the tests and record which lines each one
// executes, rank the lines by how much more often they run in failing tests than in passing ones, then try
// small changes at the most suspicious lines (another operator, a constant moved by one) and keep the first
// changed program that passes every test.
use std::collections::BTreeMap;

use algoviz::prelude::*;

// The columns of the program table.
const WHEN: usize = 0;
const RESULT: usize = 1;
const LEFT: usize = 2;
const OP: usize = 3;
const RIGHT: usize = 4;

type Line = Vec<String>;

struct Test {
    args: Vec<i64>,
    expect: i64,
}

struct Run {
    last: i64,
    ran: Vec<bool>,
}

struct Patch {
    line: usize,
    column: usize,
    text: String,
}

// The near relatives of an operator: what a slip of the hand might have typed instead.
fn swaps(op: &str) -> Vec<&'static str> {
    match op {
        "<" => vec!["<=", ">="],
        "<=" => vec!["<", ">"],
        ">" => vec![">=", "<="],
        ">=" => vec![">", "<"],
        "==" => vec!["!="],
        "!=" => vec!["=="],
        "+" => vec!["-"],
        "-" => vec!["+"],
        "*" => vec!["+"],
        _ => vec![],
    }
}

// Constants are written as digits, perhaps with a minus sign; anything else names a variable.
fn is_number(text: &str) -> bool {
    let first = text.as_bytes()[0];
    first == b'-' || first.is_ascii_digit()
}

fn number(text: &str) -> i64 {
    text.parse().expect("a constant")
}

// Run the program on one input. Each line is [when, result, left, op, right]: it sets `result` to
// `left op right`, but only if `when` is empty, names a variable that is not 0, or is "!" and a
// variable that is 0. Returns the last value assigned and, for every line, whether it ran.
fn execute(program: &[Line], names: &[String], args: &[i64]) -> Run {
    let mut values: BTreeMap<String, i64> = BTreeMap::new();
    for (k, name) in names.iter().enumerate() {
        values.insert(name.clone(), args[k]);
    }
    let value = |values: &BTreeMap<String, i64>, text: &str| {
        if is_number(text) {
            return number(text);
        }
        values.get(text).copied().unwrap_or(0)
    };
    let mut run = Run { last: 0, ran: Vec::new() };
    for line in program {
        let when = &line[WHEN];
        if !when.is_empty()
            && (if let Some(rest) = when.strip_prefix('!') {
                value(&values, rest) != 0
            } else {
                value(&values, when) == 0
            })
        {
            run.ran.push(false);
            continue;
        }
        run.ran.push(true);
        let left = value(&values, &line[LEFT]);
        let right = value(&values, &line[RIGHT]);
        run.last = match line[OP].as_str() {
            "+" => left + right,
            "-" => left - right,
            "*" => left * right,
            "<" => i64::from(left < right),
            "<=" => i64::from(left <= right),
            ">" => i64::from(left > right),
            ">=" => i64::from(left >= right),
            "==" => i64::from(left == right),
            _ => i64::from(left != right),
        };
        values.insert(line[RESULT].clone(), run.last);
    }
    run
}

// The Tarantula score of a line, in percent: the share of the failing tests that run it, against
// that share plus the share of the passing tests that run it. 0 if no failing test runs the line.
fn suspiciousness(failed_here: i64, failed: i64, passed_here: i64, passed: i64) -> i64 {
    if failed_here == 0 {
        return 0;
    }
    if passed_here == 0 {
        return 100;
    }
    (100 * failed_here * passed) / (failed_here * passed + passed_here * failed)
}

// Every small change to try on one line, as (column, new text): the operator replaced by each of
// its near relatives, then each constant moved up and down by one.
fn patches_at(line: &Line) -> Vec<(usize, String)> {
    let mut changes = Vec::new();
    for other in swaps(&line[OP]) {
        changes.push((OP, other.to_string()));
    }
    for column in [LEFT, RIGHT] {
        let text = &line[column];
        if is_number(text) {
            changes.push((column, (number(text) + 1).to_string()));
            changes.push((column, (number(text) - 1).to_string()));
        }
    }
    changes
}

// The number of the first test the program fails, or None if it passes them all.
fn first_failure(program: &[Line], names: &[String], tests: &[Test]) -> Option<usize> {
    (0..tests.len()).find(|&k| execute(program, names, &tests[k].args).last != tests[k].expect)
}

// Run every test, record the lines it executes, and score each line. Returns the scores.
fn localise(program: &[Line], names: &[String], tests: &[Test], spectrum: &mut TracedGrid) -> Vec<i64> {
    let lines = program.len();
    let count = tests.len();
    let mut failed = 0;
    let mut failed_here = vec![0; lines];
    let mut passed_here = vec![0; lines];
    for (k, test) in tests.iter().enumerate() {
        let run = execute(program, names, &test.args);
        let fails = run.last != test.expect;
        failed += if fails { 1 } else { 0 };
        spectrum.set_text(0, k, if fails { "fail" } else { "pass" });
        spectrum.mark(0, k, if fails { "target" } else { "done" });
        for at in 0..lines {
            if run.ran[at] {
                spectrum.set_text(at + 1, k, "ran");
                if fails {
                    failed_here[at] += 1;
                } else {
                    passed_here[at] += 1;
                }
            }
        }
    }
    let mut scores = Vec::new();
    for at in 0..lines {
        scores.push(suspiciousness(failed_here[at], failed, passed_here[at], count as i64 - failed));
        spectrum.set(at + 1, count, *scores.last().unwrap());
    }
    scores
}

// The lines some failing test runs, most suspicious first; equal scores keep the order of the program.
fn by_suspicion(scores: &[i64]) -> Vec<usize> {
    let mut order = Vec::new();
    for (at, &score) in scores.iter().enumerate() {
        if score > 0 {
            order.push(at);
        }
    }
    for i in 1..order.len() {
        // insertion sort: stable, and the list is short
        let mut j = i;
        while j > 0 && scores[order[j - 1]] < scores[order[j]] {
            order.swap(j - 1, j);
            j -= 1;
        }
    }
    order
}

/// The three tables `repair` writes into.
struct Views<'a> {
    code: &'a mut TracedGrid,
    spectrum: &'a mut TracedGrid,
    tried: &'a mut TracedGrid,
}

// Try the changes line by line in order of suspicion; validate each by running the tests. The first
// change that passes them all is left in the program and returned.
fn repair(
    program: &mut [Line],
    names: &[String],
    tests: &[Test],
    scores: &[i64],
    views: Views,
    t: &Tracer,
) -> Option<Patch> {
    let Views { code, spectrum, tried } = views;
    let count = tests.len();
    let mut attempts = 0;
    for at in by_suspicion(scores) {
        spectrum.mark(at + 1, count, "pivot");
        for (column, text) in patches_at(&program[at]) {
            let original = program[at][column].clone();
            program[at][column] = text.clone(); // make the candidate
            code.set_text(at, column, &text);
            code.mark(at, column, "pivot");
            attempts += 1;
            let row = tried.add_labelled_row(&format!("{}: line {}, {} to {}", attempts, at + 1, original, text));
            let failed = first_failure(program, names, tests);
            let last = failed.unwrap_or(count - 1);
            for k in 0..=last {
                // a run stops at the first failing test
                tried.set_text(row, k, if Some(k) == failed { "fail" } else { "pass" });
            }
            t.set("candidates", attempts);
            if failed.is_none() {
                tried.set_text(row, count, "keep");
                tried.mark(row, count, "path");
                code.mark(at, column, "path");
                return Some(Patch { line: at, column, text });
            }
            tried.set_text(row, count, "drop");
            program[at][column] = original.clone(); // and put the code back
            code.set_text(at, column, &original);
            code.mark(at, column, "idle");
        }
        spectrum.mark(at + 1, count, "visited");
    }
    None
}

fn test_label(test: &Test) -> String {
    let mut text = "f(".to_string();
    for (k, arg) in test.args.iter().enumerate() {
        text += &format!("{}{}", if k > 0 { ", " } else { "" }, arg);
    }
    format!("{}) = {}", text, test.expect)
}

fn tests_of(list: &Json) -> Vec<Test> {
    let mut tests = Vec::new();
    for item in list.as_array() {
        let args = item["args"].as_array().iter().map(|arg| arg.as_i64()).collect();
        tests.push(Test { args, expect: item["expect"].as_i64() });
    }
    tests
}

pub fn run(input: &Json, t: &Tracer) {
    t.legend("target", "Failing");
    t.legend("done", "Passing");
    t.legend("pivot", "Being changed");
    t.legend("visited", "No fix here");
    t.legend("path", "Patch");
    let mut program: Vec<Line> = Vec::new();
    for row in input["program"].as_array() {
        program.push(row.as_string_vec());
    }
    let given = program.clone();
    let names = input["inputs"].as_string_vec();
    let tests = tests_of(&input["tests"]);
    let held_out = tests_of(&input["held_out"]);
    let mut lines = Vec::new();
    for at in 0..program.len() {
        lines.push(format!("line {}", at + 1));
    }
    let mut code = t.table("program", &lines, &["when", "result", "left", "op", "right"]);
    for (at, line) in program.iter().enumerate() {
        for (column, text) in line.iter().enumerate() {
            if !text.is_empty() {
                code.set_text(at, column, text);
            }
        }
    }
    let mut labels = Vec::new();
    for test in &tests {
        labels.push(test_label(test));
    }
    let mut rows = vec!["verdict".to_string()];
    rows.extend(lines.iter().cloned());
    let mut columns = labels;
    columns.push("suspicion".to_string());
    let mut spectrum = t.table("spectrum", &rows, &columns);
    let scores = localise(&program, &names, &tests, &mut spectrum);
    if first_failure(&program, &names, &tests).is_none() {
        t.note(format!("The program passes all {} tests: there is nothing to repair", tests.len()));
        return;
    }
    t.note(
        "Lines that failing tests run and passing tests do not are the most suspicious. Try small changes there first",
    );
    *columns.last_mut().unwrap() = "verdict".to_string();
    let mut tried = t.table("patches", NO_LABELS, &columns);
    let views = Views { code: &mut code, spectrum: &mut spectrum, tried: &mut tried };
    let Some(patch) = repair(&mut program, &names, &tests, &scores, views, t) else {
        t.note("No single small change passes every test: the fix is outside what this search can try");
        return;
    };
    t.note(format!(
        "Line {} with {} changed to {} passes all {} tests",
        patch.line + 1,
        given[patch.line][patch.column],
        patch.text,
        tests.len()
    ));
    for test in &held_out {
        let result = execute(&program, &names, &test.args).last;
        if result != test.expect {
            t.note(format!(
                "But on a test that was held back, {}, the patched program gives {}: the patch fits the tests, not the intent",
                test_label(test),
                result
            ));
            return;
        }
    }
    if !held_out.is_empty() {
        let count = held_out.len();
        t.note(format!(
            "It also passes the {}{} held back",
            count,
            if count == 1 { " test that was" } else { " tests that were" }
        ));
    }
}
