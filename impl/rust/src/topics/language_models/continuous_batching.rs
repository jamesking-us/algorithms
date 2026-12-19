//! Continuous batching: an inference server runs a fixed number of requests side by side, one token
//! for each of them per step. Static batching fills the slots once and admits nobody until the whole
//! batch has finished, so a slot whose request ended early sits idle. Continuous batching gives a slot
//! to the next waiting request in the step it becomes free.
//!
//! Nothing is generated here: a request is an arrival time and a number of output tokens, both made up.

use algoviz::prelude::*;

// The rows of the requests table.
const ARRIVES: usize = 0;
const TOKENS: usize = 1;
const STATIC: usize = 2;
const CONTINUOUS: usize = 3;
const ROWS: [&str; 4] = ["arrives", "tokens", "static latency", "continuous latency"];

struct Request {
    arrives: i64,
    tokens: i64,
}

/// total / count to one decimal place, written the same way in every language.
fn tenths(total: i64, count: i64) -> String {
    let scaled = (total * 10 + count / 2) / count;
    format!("{}.{}", scaled / 10, scaled % 10)
}

/// Run every request to its end. Returns each one's finishing step.
#[allow(clippy::too_many_arguments)]
fn serve(
    requests: &[Request],
    slots: usize,
    continuous: bool,
    timeline: &mut TracedGrid,
    waiting: &mut TracedQueue<i64>,
    summary: &mut TracedGrid,
    t: &Tracer,
) -> Vec<i64> {
    let n = requests.len();
    let mut running: Vec<Option<usize>> = vec![None; slots]; // the request in each slot
    let mut left: Vec<i64> = requests.iter().map(|request| request.tokens).collect(); // tokens each request still has to write
    let mut finished = vec![0i64; n];
    let mut arrived = 0;
    let mut done = 0;
    let mut step = 0;
    while done < n {
        t.set("step", step);
        while arrived < n && requests[arrived].arrives <= step {
            waiting.push(arrived as i64 + 1);
            arrived += 1;
        }

        // Admission. Static batching waits until every slot is free; continuous batching fills any free slot.
        let batch_over = running.iter().all(|request| request.is_none());
        for s in 0..slots {
            if running[s].is_none() && (continuous || batch_over) && !waiting.is_empty() {
                running[s] = Some((waiting.pop() - 1) as usize);
            }
        }

        // One step of the model: every running request writes one token.
        for s in 0..slots {
            if let Some(r) = running[s] {
                timeline.set(s, step, r + 1);
                left[r] -= 1;
                if left[r] == 0 {
                    timeline.mark(s, step, "done");
                    finished[r] = step + 1;
                    done += 1;
                    summary.set(if continuous { CONTINUOUS } else { STATIC }, r, finished[r] - requests[r].arrives);
                }
            } else if !waiting.is_empty() {
                timeline.mark(s, step, "rejected"); // a free slot while somebody waits
            }
        }
        for slot in running.iter_mut() {
            if let Some(r) = *slot
                && left[r] == 0
            {
                *slot = None;
            }
        }
        step += 1;
    }
    finished
}

fn total_latency(requests: &[Request], finished: &[i64]) -> i64 {
    let mut total = 0;
    for (i, request) in requests.iter().enumerate() {
        total += finished[i] - request.arrives;
    }
    total
}

/// The latest of the finishing steps.
fn last(finished: &[i64]) -> i64 {
    let mut latest = finished[0];
    for &step in finished {
        if latest < step {
            latest = step;
        }
    }
    latest
}

pub fn run(input: &Json, t: &Tracer) {
    t.legend("done", "Last token of a request");
    t.legend("rejected", "Idle slot while a request waits");
    let mut requests = Vec::new();
    for item in input["requests"].as_array() {
        requests.push(Request { arrives: item[0].as_i64(), tokens: item[1].as_i64() });
    }
    let slots = input["slots"].as_usize();
    let n = requests.len();
    let mut numbers = Vec::new();
    for i in 0..n {
        numbers.push((i + 1).to_string());
    }
    let mut summary = t.table("requests", &ROWS, &numbers);
    let mut total_tokens = 0;
    for (i, request) in requests.iter().enumerate() {
        summary.set(ARRIVES, i, request.arrives);
        summary.set(TOKENS, i, request.tokens);
        total_tokens += request.tokens;
    }

    // A first run of each policy without drawing tells how many steps the timelines need.
    let quiet = Tracer::none();
    let mut slot_names = Vec::new();
    for s in 0..slots {
        slot_names.push(format!("slot {}", s + 1));
    }
    let longest = vec![""; (requests[n - 1].arrives + total_tokens) as usize];
    let mut horizon = 0;
    for continuous in [false, true] {
        let mut blank = quiet.table("timeline", &slot_names, &longest);
        let mut nobody = quiet.queue("waiting");
        let mut unseen = quiet.table("requests", &ROWS, &numbers);
        let finished = serve(&requests, slots, continuous, &mut blank, &mut nobody, &mut unseen, &quiet);
        if horizon < last(&finished) {
            horizon = last(&finished);
        }
    }
    let mut steps = Vec::new();
    for c in 0..horizon {
        steps.push(c.to_string());
    }
    let mut waiting = t.queue("waiting");

    t.note("Static batching: nobody is admitted until every request of the batch has finished");
    let mut static_timeline = t.table("static", &slot_names, &steps);
    let fixed = serve(&requests, slots, false, &mut static_timeline, &mut waiting, &mut summary, t);
    t.set("static: all finished at", last(&fixed));
    t.set("static: mean latency", tenths(total_latency(&requests, &fixed), n as i64));

    t.note("Continuous batching: a free slot is filled in the same step");
    let mut continuous_timeline = t.table("continuous", &slot_names, &steps);
    let rolling = serve(&requests, slots, true, &mut continuous_timeline, &mut waiting, &mut summary, t);
    t.set("continuous: all finished at", last(&rolling));
    t.set("continuous: mean latency", tenths(total_latency(&requests, &rolling), n as i64));
}
