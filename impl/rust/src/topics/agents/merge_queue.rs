//! Merge queue: branches written side by side by different agents are merged into main one at a time.
//! The queue takes the branch at its head, rebases it on the current main (a conflict if it changes a
//! line that main changed after the branch was cut), runs the tests on the rebased result, and merges
//! it or sends it back. The agents and the test suite are stand-ins: a branch is a list of line ranges,
//! and its test outcome is given by the input.

use algoviz::prelude::*;

const BASE: usize = 0; // the columns of the branches table
const TRIES: usize = 1;
const STATE: usize = 2;

/// One range of lines a branch changes, lines counted from 1.
struct Change {
    file: usize,
    lo: usize,
    hi: usize,
}

#[allow(dead_code)]
struct Outcome {
    order: Vec<usize>,        // the branches in the order they were merged
    state: Vec<&'static str>, // the final state of every branch: "main" or "out"
}

/// The traced structures the queue works on.
struct Views<'a> {
    main: &'a mut TracedGrid,
    board: &'a mut TracedGrid,
    queue: &'a mut TracedQueue<usize>,
    merged: &'a mut TracedList<usize>,
    t: &'a Tracer,
}

/// What every branch is: what it changes, how its tests go on their own, and which branch breaks it.
struct Branches<'a> {
    files: &'a [String],
    changes: &'a [Vec<Change>],
    tests: &'a [String],
    breaks_with: &'a [usize],
}

/// Process the queue until it is empty. Branches are numbered from 1; changes[b - 1] lists what branch
/// b changes. tests[b - 1] is "pass" or "fail" for the branch on its own, and breaks_with[b - 1] names
/// a branch whose presence on main makes this branch's tests fail the first time (0 for none). A branch
/// that is sent back returns to the end of the queue once if `resubmit` is set.
fn merge_queue(v: Views, branches: &Branches, resubmit: bool) -> Outcome {
    let Views { main, board, queue, merged, t } = v;
    let Branches { files, changes, tests, breaks_with } = *branches;
    let n = changes.len();
    let mut version = 0; // the number of merges main has had
    let mut merged_at = vec![0; n + 1]; // the version of main each branch made, 0 while it is not merged
    let mut base = vec![0; n + 1]; // the version of main each branch was cut from
    let mut tries = vec![0; n + 1];
    let mut state = vec!["wait"; n];
    let mut runs = 0;
    t.set("main version", version);
    for b in 1..=n {
        queue.push(b);
        board.set(b - 1, BASE, 0);
        board.set_text(b - 1, STATE, "wait");
    }
    while !queue.is_empty() {
        let b = queue.pop();
        tries[b] += 1;
        board.set(b - 1, TRIES, tries[b]);
        board.mark(b - 1, STATE, "active");
        // Rebase on main: every line the branch changes must be as it was when the branch was cut.
        let mut clash = 0;
        for change in &changes[b - 1] {
            let mut line = change.lo;
            while line <= change.hi && clash == 0 {
                let owner = main.get(change.file, line - 1) as usize;
                if owner != 0 && merged_at[owner] > base[b] {
                    clash = owner;
                    t.note(format!(
                        "Merge conflict: B{b} changes line {line} of {}, which B{owner} changed on main after B{b} was cut",
                        files[change.file]
                    ));
                }
                line += 1;
            }
            if clash != 0 {
                break;
            }
        }
        let mut passed = false;
        if clash == 0 {
            // the quality gate: the tests run on the branch as rebased, not as written
            runs += 1;
            t.set("test runs", runs);
            let other = breaks_with[b - 1];
            if tests[b - 1] != "pass" {
                t.note(format!("The tests of B{b} fail"));
            } else if other != 0 && merged_at[other] > 0 && tries[b] == 1 {
                t.note(format!(
                    "B{b} passed its tests on its own, but on top of B{other} they fail: only testing the rebased \
                     result shows it"
                ));
            } else {
                passed = true;
            }
        }
        if passed {
            version += 1;
            merged_at[b] = version;
            for change in &changes[b - 1] {
                for line in change.lo..=change.hi {
                    main.set(change.file, line - 1, b);
                }
            }
            merged.append(b);
            t.set("main version", version);
            state[b - 1] = "main";
            board.set_text(b - 1, STATE, "main");
            board.mark(b - 1, STATE, "done");
        } else if resubmit && tries[b] == 1 {
            // back to its agent, which redoes the work on today's main
            base[b] = version;
            board.set(b - 1, BASE, version);
            board.set_text(b - 1, STATE, "back");
            board.mark(b - 1, STATE, "frontier");
            queue.push(b);
        } else {
            state[b - 1] = "out";
            board.set_text(b - 1, STATE, "out");
            board.mark(b - 1, STATE, "rejected");
        }
    }
    Outcome { order: merged.items().to_vec(), state }
}

/// A branch and what it changes, as a row heading: "B2: api.py 4-7".
fn describe(b: usize, changes: &[Change], files: &[String]) -> String {
    let parts: Vec<String> =
        changes.iter().map(|change| format!("{} {}-{}", files[change.file], change.lo, change.hi)).collect();
    format!("B{b}: {}", parts.join(", "))
}

pub fn run(input: &Json, t: &Tracer) {
    t.legend("active", "At the head of the queue");
    t.legend("done", "Merged");
    t.legend("frontier", "Sent back");
    t.legend("rejected", "Dropped");
    let files = input["files"].as_string_vec();
    let mut changes: Vec<Vec<Change>> = Vec::new();
    let mut tests = Vec::new();
    let mut breaks_with = Vec::new();
    let mut headings = Vec::new();
    for branch in input["branches"].as_array() {
        let ranges: Vec<Change> = branch["changes"]
            .as_array()
            .iter()
            .map(|change| Change { file: change[0].as_usize(), lo: change[1].as_usize(), hi: change[2].as_usize() })
            .collect();
        headings.push(describe(changes.len() + 1, &ranges, &files));
        changes.push(ranges);
        tests.push(branch["tests"].as_str().to_string());
        breaks_with.push(branch["breaks_with"].as_usize());
    }
    let n = changes.len();
    let numbers: Vec<String> = (1..=input["lines"].as_i64()).map(|line| line.to_string()).collect();
    let mut main = t.table("main", &files, &numbers);
    let mut board = t.table("branches", &headings, &["base", "tries", "state"]);
    let mut queue = t.queue("queue");
    let mut merged = t.list("merged");
    let outcome = merge_queue(
        Views { main: &mut main, board: &mut board, queue: &mut queue, merged: &mut merged, t },
        &Branches { files: &files, changes: &changes, tests: &tests, breaks_with: &breaks_with },
        input["resubmit"].as_bool(),
    );
    let mut turns = 0;
    for b in 0..n {
        turns += board.value(b, TRIES);
    }
    t.note(format!(
        "{} of {n} branches are on main, after {turns} turns at the head of the queue",
        outcome.order.len()
    ));
}
