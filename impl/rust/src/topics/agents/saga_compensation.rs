//! Saga with compensation: an action made of steps in separate systems that share no transaction. Every
//! step has a compensating action that undoes it. When a step fails, the steps already done are undone in
//! reverse order. A compensation can fail too, or succeed with its reply lost, so it is retried and must
//! be safe to run twice. A step with no compensation cannot be taken back, which is why such a step
//! belongs at the end. The systems are stand-ins: a step sets a flag, its compensation clears it, and a
//! script says which calls fail.

use algoviz::prelude::*;

const STATE: usize = 0; // the columns of the saga's table
const EFFECT: usize = 1;
const TRIES: usize = 2;
const RESULT: usize = 0; // the column of the log

struct Step {
    name: String,
    undo: String,            // the name of its compensation, "" if it has none
    undo_fails: Vec<String>, // the first attempts of the compensation: "error" or "lost"
}

struct Ended {
    outcome: &'static str, // "completed", "compensated" or "inconsistent"
    effect: Vec<i64>,      // for every step, whether its effect is in the world (1) or not (0)
}

/// Run the steps in order; step `fail_at` fails (-1: none does). On a failure, compensate the steps done
/// so far, last first. A scripted "error" fails before doing anything; "lost" undoes the step but loses
/// the reply.
fn run_saga(
    saga: &mut TracedGrid,
    log: &mut TracedGrid,
    t: &Tracer,
    steps: &[Step],
    fail_at: i64,
    max_tries: i64,
) -> Ended {
    let n = steps.len();
    let mut effect = vec![0; n];
    let mut done = 0;
    for (s, step) in steps.iter().enumerate() {
        let row = log.add_labelled_row(&step.name);
        if s as i64 == fail_at {
            log.set_text(row, RESULT, "fail");
            log.mark(row, RESULT, "rejected");
            saga.set_text(s, STATE, "fail");
            saga.mark(s, STATE, "rejected");
            break;
        }
        effect[s] = 1;
        done += 1;
        log.set_text(row, RESULT, "ok");
        saga.set_text(s, STATE, "done");
        saga.mark(s, STATE, "done");
        saga.set(s, EFFECT, 1);
    }
    if done == n {
        return Ended { outcome: "completed", effect };
    }
    t.note(format!(
        "\"{}\" failed: there is no transaction to roll back, so the {done}{} already done must be undone one by \
         one, last first",
        steps[fail_at as usize].name,
        if done == 1 { " step" } else { " steps" }
    ));
    let mut clean = true;
    for s in (0..done).rev() {
        let step = &steps[s];
        if step.undo.is_empty() {
            clean = false;
            saga.set_text(s, STATE, "kept");
            saga.mark(s, STATE, "target");
            t.note(format!(
                "\"{}\" has no compensation: its effect stays although the saga is being undone",
                step.name
            ));
            continue;
        }
        let mut tries = 0;
        let mut undone = false;
        while !undone && tries < max_tries {
            tries += 1;
            saga.set(s, TRIES, tries);
            let row = log.add_labelled_row(&format!("undo: {}", step.undo));
            let fate = if tries as usize <= step.undo_fails.len() {
                step.undo_fails[tries as usize - 1].as_str()
            } else {
                "ok"
            };
            if fate == "error" {
                // the compensation did nothing
                log.set_text(row, RESULT, "fail");
                log.mark(row, RESULT, "rejected");
                continue;
            }
            if effect[s] == 1 {
                effect[s] = 0;
                saga.set(s, EFFECT, 0);
            }
            if fate == "lost" {
                // the step is undone, but the saga was not told
                log.set_text(row, RESULT, "lost");
                log.mark(row, RESULT, "frontier");
                t.note(format!(
                    "\"{}\" worked but its reply was lost. The saga cannot tell, so it runs the compensation again: \
                     undoing what is already undone must count as success",
                    step.undo
                ));
                continue;
            }
            undone = true;
            log.set_text(row, RESULT, "ok");
            saga.set_text(s, STATE, "undo");
            saga.mark(s, STATE, "visited");
        }
        if !undone {
            clean = false;
            saga.set_text(s, STATE, "help");
            saga.mark(s, STATE, "rejected");
            t.note(format!(
                "\"{}\" did not succeed in {max_tries} tries: the saga stops retrying and a person must finish the \
                 clean-up",
                step.undo
            ));
        }
    }
    Ended { outcome: if clean { "compensated" } else { "inconsistent" }, effect }
}

pub fn run(input: &Json, t: &Tracer) {
    t.legend("done", "Done");
    t.legend("rejected", "Failed");
    t.legend("visited", "Compensated");
    t.legend("frontier", "Reply lost");
    t.legend("target", "Cannot be undone");
    let steps: Vec<Step> = input["steps"]
        .as_array()
        .iter()
        .map(|item| Step {
            name: item["name"].as_str().to_string(),
            undo: item["undo"].as_str().to_string(),
            undo_fails: item["undo_fails"].as_string_vec(),
        })
        .collect();
    let names: Vec<String> = steps.iter().map(|step| step.name.clone()).collect();
    let mut saga = t.table("saga", &names, &["state", "effect", "undo tries"]);
    let mut log = t.table("log", NO_LABELS, &["result"]);
    let ended = run_saga(&mut saga, &mut log, t, &steps, input["fail_at"].as_i64(), input["max_tries"].as_i64());
    if ended.outcome == "completed" {
        t.note(format!("All {} steps succeeded: the saga is complete and nothing had to be undone", names.len()));
    } else if ended.outcome == "compensated" {
        t.note("Every completed step has been compensated: the systems are back where they started");
    } else {
        let left: Vec<&str> =
            names.iter().zip(&ended.effect).filter(|&(_, &e)| e == 1).map(|(name, _)| name.as_str()).collect();
        t.note(format!(
            "The saga failed and its clean-up is not finished. Still in effect: {}",
            if left.is_empty() { "nothing, but the saga could not confirm it".to_string() } else { left.join(", ") }
        ));
    }
}
