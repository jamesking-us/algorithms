//! Mutation testing: to find out how good a test suite is, break the code on purpose and see whether the
//! tests notice. Each mutant is the function with one small change: one operator swapped or one constant
//! moved by one. A mutant is killed if some test fails on it, and survives if every test still passes; the
//! share of mutants killed is the mutation score.

use algoviz::prelude::*;
use std::collections::HashMap;

const RESULT: usize = 0; // the columns of the program table
const LEFT: usize = 1;
const OP: usize = 2;
const RIGHT: usize = 3;
const ELSE: usize = 4;

type Program = Vec<Vec<String>>;

struct Test {
    args: Vec<i64>,
    expect: i64,
}

struct Change {
    line: usize,
    column: usize,
    text: String,
}

/// The near relatives each operator is swapped for.
fn swaps(op: &str) -> &'static [&'static str] {
    match op {
        "<" => &["<=", ">="],
        "<=" => &["<", ">"],
        ">" => &[">=", "<="],
        ">=" => &[">", "<"],
        "==" => &["!="],
        "!=" => &["=="],
        "+" => &["-"],
        "-" => &["+"],
        "*" => &["+"],
        _ => &[],
    }
}

/// Constants are written as digits, perhaps with a minus sign; anything else names a variable.
fn is_number(text: &str) -> bool {
    let first = text.as_bytes()[0];
    first == b'-' || first.is_ascii_digit()
}

fn number(text: &str) -> i64 {
    text.parse().expect("not a number")
}

fn value(text: &str, values: &HashMap<String, i64>) -> i64 {
    if is_number(text) { number(text) } else { values[text] }
}

/// Run the program on one input. Each line is [result, left, op, right] or, for a choice,
/// [result, condition, "?", if true, if false]. The value of the last line is returned.
fn evaluate(program: &Program, names: &[String], args: &[i64]) -> i64 {
    let mut values: HashMap<String, i64> = HashMap::new();
    for (name, &arg) in names.iter().zip(args) {
        values.insert(name.clone(), arg);
    }
    let mut last = 0;
    for line in program {
        let left = value(&line[LEFT], &values);
        let op = line[OP].as_str();
        if op == "?" {
            last = if left != 0 { value(&line[RIGHT], &values) } else { value(&line[ELSE], &values) };
        } else {
            let right = value(&line[RIGHT], &values);
            last = match op {
                "+" => left + right,
                "-" => left - right,
                "*" => left * right,
                "<" => (left < right) as i64,
                "<=" => (left <= right) as i64,
                ">" => (left > right) as i64,
                ">=" => (left >= right) as i64,
                "==" => (left == right) as i64,
                _ => (left != right) as i64,
            };
        }
        values.insert(line[RESULT].clone(), last);
    }
    last
}

/// Every single change to try, as (line, column, new text): each operator replaced by its near relatives,
/// and each constant moved up and down by one.
fn mutations(program: &Program) -> Vec<Change> {
    let mut changes = Vec::new();
    for (at, line) in program.iter().enumerate() {
        for other in swaps(&line[OP]) {
            changes.push(Change { line: at, column: OP, text: other.to_string() });
        }
        for column in LEFT..line.len() {
            if column != OP && is_number(&line[column]) {
                changes.push(Change { line: at, column, text: (number(&line[column]) + 1).to_string() });
                changes.push(Change { line: at, column, text: (number(&line[column]) - 1).to_string() });
            }
        }
    }
    changes
}

/// The number of the first test the program fails, or none if it passes them all.
fn first_failure(program: &Program, names: &[String], tests: &[Test]) -> Option<usize> {
    tests.iter().position(|test| evaluate(program, names, &test.args) != test.expect)
}

/// Run the suite on every mutant. Return how many were killed and how many there were.
fn mutation_score(
    program: &mut Program,
    names: &[String],
    tests: &[Test],
    code: &mut TracedGrid,
    results: &mut TracedGrid,
    t: &Tracer,
) -> (usize, usize) {
    let mut killed = 0;
    let changes = mutations(program);
    let verdict = tests.len();
    for (number, change) in changes.iter().enumerate() {
        let original = program[change.line][change.column].clone();
        program[change.line][change.column] = change.text.clone(); // make the mutant
        code.set_text(change.line, change.column, &change.text);
        code.mark(change.line, change.column, "pivot");
        let row = results.add_labelled_row(&format!(
            "{}: line {}, {original} to {}",
            number + 1,
            change.line + 1,
            change.text
        ));
        let failed = first_failure(program, names, tests);
        let last = failed.unwrap_or(verdict - 1);
        for k in 0..=last {
            // a run stops at the first failing test
            results.set_text(row, k, if Some(k) == failed { "fail" } else { "pass" });
        }
        if failed.is_some() {
            killed += 1;
            results.set_text(row, verdict, "dead");
            results.mark(row, verdict, "done");
        } else {
            results.set_text(row, verdict, "live");
            results.mark(row, verdict, "rejected");
        }
        program[change.line][change.column] = original.clone(); // and put the code back
        code.set_text(change.line, change.column, &original);
        code.mark(change.line, change.column, "idle");
        t.set("killed", format!("{killed} of {}", number + 1));
    }
    (killed, changes.len())
}

pub fn run(input: &Json, t: &Tracer) {
    t.legend("done", "Killed");
    t.legend("rejected", "Survived");
    t.legend("pivot", "Mutated");
    let mut program: Program = input["program"].as_array().iter().map(Json::as_string_vec).collect();
    let names = input["inputs"].as_string_vec();
    let tests: Vec<Test> = input["tests"]
        .as_array()
        .iter()
        .map(|test| Test { args: test["args"].as_i64_vec(), expect: test["expect"].as_i64() })
        .collect();
    let rows: Vec<String> = (0..program.len()).map(|at| (at + 1).to_string()).collect();
    let mut code = t.table("program", &rows, &["result", "left", "op", "right", "else"]);
    for (at, line) in program.iter().enumerate() {
        for (column, cell) in line.iter().enumerate() {
            code.set_text(at, column, cell);
        }
    }
    let labels: Vec<String> = tests
        .iter()
        .map(|test| {
            let args: Vec<String> = test.args.iter().map(i64::to_string).collect();
            format!("f({}) = {}", args.join(", "), test.expect)
        })
        .collect();
    let mut columns = labels.clone();
    columns.push("verdict".to_string());
    let mut results = t.table("mutants", NO_LABELS, &columns);
    if let Some(failed) = first_failure(&program, &names, &tests) {
        t.note(format!(
            "The unchanged program fails test {} ({}): the suite must pass before mutants mean anything",
            failed + 1,
            labels[failed]
        ));
        return;
    }
    t.note(format!("The unchanged program passes all {} tests. Now change it, one small thing at a time", tests.len()));
    let (killed, total) = mutation_score(&mut program, &names, &tests, &mut code, &mut results, t);
    if total == 0 {
        t.note("There is nothing to mutate in this program");
    } else if killed == total {
        t.note(format!("All {total} mutants are killed: every small change to the code makes some test fail"));
    } else {
        let alive = total - killed;
        t.note(format!(
            "Mutation score {killed} of {total}: {alive} {}, so the tests would not notice {} to the code",
            if alive == 1 { "mutant survives" } else { "mutants survive" },
            if alive == 1 { "that change" } else { "those changes" }
        ));
    }
}
