//! Lamport clocks: every process keeps a counter. It ticks the counter at each of its events, stamps
//! the counter on every message it sends, and on receiving a message sets the counter past both its
//! own value and the stamp. If one event happened before another, its clock is smaller; the converse
//! does not hold, and the queries at the end show why.

use algoviz::prelude::*;

const CLOCK: usize = 0; // the column of the clocks table
const STAMP: usize = 0; // the column of the messages table

/// An event: "local" at a process, "send" from a process to `other`, or "receive" of message `other`.
struct Event {
    kind: String,
    process: usize,
    other: i64,
}

/// Events are named a, b, c, ... in the order they happen.
fn name(k: usize) -> String {
    ((b'a' + k as u8) as char).to_string()
}

/// Run the events in order and return the clock value of each. Messages are numbered from 0 in
/// the order they were sent. Time runs to the right on the timeline; each process is a line, the
/// first at the top. Point q is the name of process q, and point p + k is event k.
fn lamport(processes: &[String], events: &[Event], timeline: &mut TracedPlane, t: &Tracer) -> Vec<i64> {
    let p = processes.len();
    let n = events.len();
    let mut message_names: Vec<String> = Vec::new();
    for event in events {
        if event.kind == "send" {
            message_names.push(format!(
                "m{} {} to {}",
                message_names.len() + 1,
                processes[event.process],
                processes[event.other as usize]
            ));
        }
    }
    let mut clocks = t.table("clocks", processes, &["clock"]);
    let mut messages = t.table("messages", &message_names, &["stamp"]);
    for q in 0..p {
        clocks.set(q, CLOCK, 0);
        timeline.add_with(0, (p - q) as i64, processes[q].as_str(), "diamond");
        timeline.extend(&processes[q], 0, (p - q) as i64);
    }

    let mut clock_of = vec![0i64; n];
    let mut sent_by: Vec<usize> = Vec::new(); // the event that sent each message
    for k in 0..n {
        let kind = events[k].kind.as_str();
        let q = events[k].process;
        let clock = if kind == "receive" {
            let m = events[k].other;
            let stamp = messages.get(m, STAMP);
            let local = clocks.get(q, CLOCK);
            local.max(stamp) + 1 // jump past everything the sender had seen
        } else {
            clocks.get(q, CLOCK) + 1 // a local event or a send: just tick
        };
        clocks.set(q, CLOCK, clock);
        clock_of[k] = clock;
        timeline.extend(&processes[q], (k + 1) as i64, (p - q) as i64);
        timeline.add_with((k + 1) as i64, (p - q) as i64, format!("{}:{clock}", name(k)).as_str(), "dot");
        if kind == "send" {
            let m = sent_by.len();
            sent_by.push(k);
            messages.set(m, STAMP, clock); // the message carries the sender's clock
            messages.mark(m, STAMP, "frontier");
        } else if kind == "receive" {
            let m = events[k].other as usize;
            let sender = events[sent_by[m]].process;
            timeline.path(
                &format!("m{}", m + 1),
                &[((sent_by[m] + 1) as f64, (p - sender) as f64), ((k + 1) as f64, (p - q) as f64)],
                false,
                "path",
            );
            messages.mark(m, STAMP, "done");
        }
    }
    for q in 0..p {
        timeline.extend(&processes[q], (n + 1) as i64, (p - q) as i64);
    }
    clock_of
}

/// The events that happened before event k, in order: those reached by walking back along each
/// process's line and from every receive to its send.
fn happened_before(p: usize, events: &[Event], k: usize) -> Vec<usize> {
    let n = events.len();
    let mut sent_by = Vec::new();
    let mut previous: Vec<Option<usize>> = vec![None; n]; // the event before on the same process
    let mut last: Vec<Option<usize>> = vec![None; p];
    for e in 0..n {
        if events[e].kind == "send" {
            sent_by.push(e);
        }
        previous[e] = last[events[e].process];
        last[events[e].process] = Some(e);
    }
    let mut seen = vec![false; n];
    let mut stack = vec![k];
    while let Some(e) = stack.pop() {
        let mut before = vec![previous[e]];
        if events[e].kind == "receive" {
            before.push(Some(sent_by[events[e].other as usize]));
        }
        for b in before.into_iter().flatten() {
            if !seen[b] {
                seen[b] = true;
                stack.push(b);
            }
        }
    }
    (0..n).filter(|&e| seen[e]).collect()
}

/// Show everything that happened before event b, then say whether event a (earlier in the run) is
/// among it. Return whether a happened before b.
fn compare(
    timeline: &TracedPlane,
    p: usize,
    events: &[Event],
    clock_of: &[i64],
    a: usize,
    b: usize,
    t: &Tracer,
) -> bool {
    let past = happened_before(p, events, b);
    if !past.is_empty() {
        let points: Vec<usize> = past.iter().map(|&e| p + e).collect();
        timeline.mark_all(&points, "visited");
    }
    timeline.mark(p + b, "target");
    timeline.mark(p + a, "pivot");
    let before = past.contains(&a);
    let ca = clock_of[a];
    let cb = clock_of[b];
    let (na, nb) = (name(a), name(b));
    if before {
        t.note(format!("{na} happened before {nb}, so its clock is smaller: {ca} < {cb}"));
    } else if clock_of[a] < clock_of[b] {
        t.note(format!(
            "{na} and {nb} are concurrent: no chain of messages joins them, yet {ca} < {cb}. A smaller clock does not mean happened before"
        ));
    } else {
        t.note(format!(
            "{na} and {nb} are concurrent, and {ca} >= {cb} alone proves that {na} did not happen before {nb}"
        ));
    }
    let mut shown = past;
    shown.push(b);
    if !before {
        shown.push(a);
    }
    shown.sort();
    let points: Vec<usize> = shown.iter().map(|&e| p + e).collect();
    timeline.mark_all(&points, "idle");
    before
}

pub fn run(input: &Json, t: &Tracer) {
    t.legend("frontier", "In flight");
    t.legend("done", "Delivered");
    t.legend("path", "Message");
    t.legend("visited", "Happened before");
    t.legend("pivot", "First event");
    t.legend("target", "Second event");
    let processes = input["processes"].as_string_vec();
    let mut events = Vec::new();
    for event in input["events"].as_array() {
        let other = if event.len() > 2 { event[2].as_i64() } else { -1 };
        events.push(Event { kind: event[0].as_str().to_string(), process: event[1].as_usize(), other });
    }
    let p = processes.len();
    let mut timeline = t.plane(
        "timeline",
        &Json::object(vec![
            ("x_min", Json::from(0)),
            ("x_max", Json::from(events.len() + 1)),
            ("y_min", Json::from(0)),
            ("y_max", Json::from(p + 1)),
            ("x_label", Json::from("time")),
        ]),
    );
    let clock_of = lamport(&processes, &events, &mut timeline, t);
    for query in input["queries"].as_array() {
        compare(&timeline, p, &events, &clock_of, query[0].as_usize(), query[1].as_usize(), t);
    }
}
