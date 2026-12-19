//! Vector clocks: every process keeps one counter per process. It ticks its own entry at each of its
//! events, stamps the whole vector on every message, and on receiving a message takes the larger of
//! each pair of entries before ticking. Comparing two events' vectors entry by entry then tells
//! exactly whether one happened before the other or the two are concurrent.

use algoviz::prelude::*;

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

/// Run the events in order and return the table of each event's vector. Messages are numbered from
/// 0 in the order they were sent. Time runs to the right on the timeline; each process is a line,
/// the first at the top.
fn vector_clocks(processes: &[String], events: &[Event], timeline: &mut TracedPlane, t: &Tracer) -> TracedGrid {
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
    let event_names: Vec<String> = (0..n).map(|k| format!("{} at {}", name(k), processes[events[k].process])).collect();
    let mut clocks = t.table("clocks", processes, processes); // row q is process q's vector
    let mut messages = t.table("messages", &message_names, processes);
    let mut vectors = t.table("vectors", &event_names, processes);
    for q in 0..p {
        for r in 0..p {
            clocks.set(q, r, 0);
        }
        timeline.add_with(0, (p - q) as i64, processes[q].as_str(), "diamond");
        timeline.extend(&processes[q], 0, (p - q) as i64);
    }

    let mut sent_by: Vec<usize> = Vec::new(); // the event that sent each message
    for k in 0..n {
        let kind = events[k].kind.as_str();
        let q = events[k].process;
        if kind == "receive" {
            let m = events[k].other as usize;
            for r in 0..p {
                let stamp = messages.get(m, r);
                let own = clocks.get(q, r);
                if stamp > own {
                    clocks.set(q, r, stamp); // learn what the sender knew
                }
            }
            for r in 0..p {
                messages.mark(m, r, "done");
            }
        }
        let own = clocks.get(q, q);
        clocks.set(q, q, own + 1); // every event ticks the process's own entry
        for r in 0..p {
            vectors.set(k, r, clocks.value(q, r));
        }
        timeline.extend(&processes[q], (k + 1) as i64, (p - q) as i64);
        timeline.add_with((k + 1) as i64, (p - q) as i64, name(k).as_str(), "dot");
        if kind == "send" {
            let m = sent_by.len();
            sent_by.push(k);
            for r in 0..p {
                messages.set(m, r, clocks.value(q, r)); // the message carries the whole vector
            }
            for r in 0..p {
                messages.mark(m, r, "frontier");
            }
        } else if kind == "receive" {
            let m = events[k].other as usize;
            let sender = events[sent_by[m]].process;
            timeline.path(
                &format!("m{}", m + 1),
                &[((sent_by[m] + 1) as f64, (p - sender) as f64), ((k + 1) as f64, (p - q) as f64)],
                false,
                "path",
            );
        }
    }
    for q in 0..p {
        timeline.extend(&processes[q], (n + 1) as i64, (p - q) as i64);
    }
    vectors
}

/// Compare the vectors of events a and b entry by entry. Return -1 if a happened before b, 1 if b
/// happened before a, and 0 if they are concurrent (or the same event).
fn compare(vectors: &TracedGrid, timeline: &TracedPlane, p: usize, a: usize, b: usize, t: &Tracer) -> i64 {
    timeline.mark_all(&[p + a, p + b], "active");
    let mut smaller = 0; // entries where a's vector is smaller
    let mut larger = 0; // entries where a's vector is larger
    for r in 0..p {
        let va = vectors.get(a, r);
        let vb = vectors.get(b, r);
        vectors.mark(b, r, "active");
        if va < vb {
            smaller += 1;
            vectors.mark(a, r, "target");
        } else if va > vb {
            larger += 1;
            vectors.mark(a, r, "rejected");
        } else {
            vectors.mark(a, r, "pivot");
        }
    }
    let (na, nb) = (name(a), name(b));
    let result = if smaller > 0 && larger == 0 {
        t.note(format!("No entry of {na} is larger and at least one is smaller: {na} happened before {nb}"));
        -1
    } else if larger > 0 && smaller == 0 {
        t.note(format!("No entry of {na} is smaller and at least one is larger: {nb} happened before {na}"));
        1
    } else {
        t.note(format!("{na} is smaller in one entry and larger in another: {na} and {nb} are concurrent"));
        0
    };
    for r in 0..p {
        vectors.mark(a, r, "idle");
        vectors.mark(b, r, "idle");
    }
    timeline.mark_all(&[p + a, p + b], "idle");
    result
}

pub fn run(input: &Json, t: &Tracer) {
    t.legend("frontier", "In flight");
    t.legend("done", "Delivered");
    t.legend("path", "Message");
    t.legend("active", "Compared");
    t.legend("target", "Smaller");
    t.legend("rejected", "Larger");
    t.legend("pivot", "Equal");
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
    let vectors = vector_clocks(&processes, &events, &mut timeline, t);
    for query in input["queries"].as_array() {
        compare(&vectors, &timeline, p, query[0].as_usize(), query[1].as_usize(), t);
    }
}
