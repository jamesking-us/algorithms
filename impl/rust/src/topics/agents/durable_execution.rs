//! Durable execution: a workflow writes the result of every step to a log before it moves on. When the
//! process crashes and starts again, the workflow runs from the top, but a step whose result is in the
//! log is not run again: its logged result is used, so its side effect happens once. Beside it, the
//! same workflow with no log, which repeats everything after a crash. The steps are stand-ins: each
//! only counts how often it really ran, and returns a number that differs from run to run.

use algoviz::prelude::*;

const RUNS: usize = 0; // the columns of a workflow's table
const RESULT: usize = 1;
const UNDONE: usize = 2;
const LOGGED: usize = 0; // the column of the log

struct Crash {
    step: usize,
    phase: String, // "before" the step really runs, or "after" its side effect but before its log record
}

#[allow(dead_code)]
struct Outcome {
    runs: Vec<i64>,    // how often each step really ran
    undone: Vec<i64>,  // how often it was undone
    results: Vec<i64>, // the results of the last run
}

/// Run the steps in order until all are done, restarting from the top after every crash. With a log, a
/// step that is in it is replayed, not run. `crashes` lists the crash points in the order they strike.
/// With a log, once step rewind_after is first logged the workflow is rewound to the checkpoint after
/// the first rewind_to steps (-1 for no rewind).
fn run_workflow(
    t: &Tracer,
    names: &[String],
    table: &mut TracedGrid,
    mut log: Option<&mut TracedGrid>,
    crashes: &[Crash],
    rewind: (i64, i64),
) -> Outcome {
    let (rewind_after, rewind_to) = rewind;
    let n = names.len();
    let crash_count = crashes.len();
    let mut runs = vec![0; n];
    let mut undone = vec![0; n];
    let mut results = vec![0; n];
    let mut entries = 0; // steps whose results are in the log
    let mut next_crash = 0;
    let mut rewound = false;
    let mut starts = 0;
    loop {
        starts += 1;
        t.set("process starts", starts);
        let mut crashed = false;
        let mut s = 0;
        while s < n && !crashed {
            if let Some(log) = log.as_deref_mut()
                && s < entries
            {
                // replay: take the logged result, do nothing
                results[s] = log.get(s, LOGGED);
                table.set(s, RESULT, results[s]);
                table.mark(s, RESULT, "visited");
                s += 1;
                continue;
            }
            if next_crash < crash_count && crashes[next_crash].step == s && crashes[next_crash].phase == "before" {
                next_crash += 1;
                crashed = true;
                continue;
            }
            runs[s] += 1; // the side effect happens in the world
            table.set(s, RUNS, runs[s]);
            if runs[s] - undone[s] > 1 {
                table.mark(s, RUNS, "rejected");
            }
            results[s] = 100 * (s as i64 + 1) + runs[s];
            table.set(s, RESULT, results[s]);
            if next_crash < crash_count && crashes[next_crash].step == s && crashes[next_crash].phase == "after" {
                next_crash += 1;
                crashed = true;
                continue;
            }
            if let Some(log) = log.as_deref_mut() {
                // the checkpoint: the result is safe before the next step starts
                if entries == log.rows() {
                    log.add_labelled_row(&names[s]);
                }
                log.set(entries, LOGGED, results[s]);
                log.mark(entries, LOGGED, "done");
                entries += 1;
                if s as i64 == rewind_after && !rewound {
                    rewound = true;
                    let checkpoint = if rewind_to > 0 { names[rewind_to as usize - 1].as_str() } else { "the start" };
                    t.note(format!(
                        "Rewind to the checkpoint after {checkpoint}: the later steps are undone, newest first, and \
                         their log records dropped"
                    ));
                    let rewind_to = rewind_to as usize;
                    for k in (rewind_to..entries).rev() {
                        undone[k] += 1;
                        results[k] = 0;
                        table.set(k, UNDONE, undone[k]);
                        table.clear(k, RESULT);
                        log.clear(k, LOGGED);
                        log.mark(k, LOGGED, "idle");
                    }
                    entries = rewind_to;
                    s = rewind_to;
                    continue;
                }
            }
            s += 1;
        }
        if !crashed {
            return Outcome { runs, undone, results };
        }
        if log.is_none() {
            t.note(
                "Crash: the process dies and its memory is lost. Nothing records what was done, so the restart begins \
                 again",
            );
        } else if entries == 0 {
            t.note("Crash: the process dies and its memory is lost. The log is empty, so the restart begins again");
        } else {
            t.note(format!(
                "Crash: the process dies and its memory is lost. The log survives: the restart replays {entries}{} \
                 from it",
                if entries == 1 { " step" } else { " steps" }
            ));
        }
        for k in 0..n {
            // the results held in memory are gone
            if results[k] != 0 {
                results[k] = 0;
                table.clear(k, RESULT);
                table.mark(k, RESULT, "idle");
            }
        }
    }
}

/// The names of the steps whose side effect happened more than once without being undone.
fn repeated(names: &[String], outcome: &Outcome) -> String {
    let mut found = String::new();
    for (s, name) in names.iter().enumerate() {
        if outcome.runs[s] - outcome.undone[s] > 1 {
            found += if found.is_empty() { "" } else { ", " };
            found += name;
        }
    }
    found
}

pub fn run(input: &Json, t: &Tracer) {
    t.legend("visited", "Replayed from the log");
    t.legend("done", "Logged");
    t.legend("rejected", "Side effect repeated");
    let names = input["steps"].as_string_vec();
    let crashes: Vec<Crash> = input["crashes"]
        .as_array()
        .iter()
        .map(|crash| Crash { step: crash[0].as_usize(), phase: crash[1].as_str().to_string() })
        .collect();
    let mut plain = t.table("without log", &names, &["runs", "result"]);
    let mut twice = repeated(&names, &run_workflow(t, &names, &mut plain, None, &crashes, (-1, 0)));
    if !twice.is_empty() {
        t.note(format!("Without a log, the restart repeated the side effects of: {twice}"));
    }
    let rewind_after = input["rewind_after"].as_i64();
    let mut columns = vec!["runs", "result"];
    if rewind_after >= 0 {
        columns.push("undone");
    }
    let mut durable = t.table("with log", &names, &columns);
    let mut log = t.table("log", NO_LABELS, &["result"]);
    twice = repeated(
        &names,
        &run_workflow(t, &names, &mut durable, Some(&mut log), &crashes, (rewind_after, input["rewind_to"].as_i64())),
    );
    if !twice.is_empty() {
        t.note(format!(
            "Even with the log, this ran twice: {twice}. The crash fell between its side effect and its log record, \
             so the step must be safe to repeat"
        ));
    } else if rewind_after < 0 {
        t.note("With the log, every side effect happened exactly once");
    }
}
