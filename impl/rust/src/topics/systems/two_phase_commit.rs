//! Two-phase commit: a coordinator makes every participant of a distributed transaction commit, or
//! every one abort. In the first phase it asks each to prepare; a participant that can commit writes
//! "prepared" to its log and votes yes, and from then on may not decide alone. In the second phase the
//! coordinator commits if every vote was yes, aborts if any was no or never came, writes the decision
//! to its own log, and tells everyone.

use algoviz::prelude::*;

const COORDINATOR: usize = 0; // node 0 of the graph; the participants are nodes 1 .. n

fn join(names: &[String]) -> String {
    names.join(", ")
}

/// Append a record to a log, which is forced to disk before anything else happens.
fn write(log: &mut TracedText, record: &str) {
    if log.size() == 0 {
        log.append(record);
    } else {
        log.append(&format!(" {record}"));
    }
}

/// The coordinator crashes and restarts `downtime` ticks later. Return the time it restarts.
fn coordinator_down(g: &TracedGraph, votes: &[String], mut time: i64, downtime: i64, t: &Tracer) -> i64 {
    g.mark_node(COORDINATOR, "pivot");
    let mut waiting = Vec::new();
    for p in 1..g.size() {
        if votes[p - 1] == "yes" {
            waiting.push(g.label(p).to_string());
        }
    }
    if !waiting.is_empty() {
        t.note(format!(
            "The coordinator is down. {} voted yes, so they may neither commit nor abort on their own: they block, holding their locks",
            join(&waiting)
        ));
    }
    time += downtime;
    t.set("time", time);
    g.mark_node(COORDINATOR, "active");
    time
}

/// Run one transaction and return the outcome, "commit" or "abort". votes[p] is how participant
/// p + 1 answers the prepare request: "yes", "no", or "silent" (it has crashed). crash is when the
/// coordinator crashes: "none", "before-decision" or "after-decision"; it is down for `downtime` ticks.
fn two_phase_commit(g: &TracedGraph, votes: &[String], timeout: i64, crash: &str, downtime: i64, t: &Tracer) -> String {
    let n = g.size() - 1;
    let mut logs: Vec<TracedText> = (0..=n).map(|node| t.text(&format!("{} log", g.label(node)), "")).collect();
    let mut time = 0;
    t.set("time", time);

    // Phase 1: prepare. Every participant must say whether it can commit.
    write(&mut logs[COORDINATOR], "prepare");
    g.mark_node(COORDINATOR, "active");
    for p in 1..=n {
        g.label_edge(COORDINATOR, p, "prepare");
    }
    time += 1;
    t.set("time", time);
    for p in 1..=n {
        let vote = votes[p - 1].as_str();
        if vote == "silent" {
            g.mark_node(p, "pivot"); // crashed: the request is never answered
        } else if vote == "yes" {
            write(&mut logs[p], "prepared"); // promise to commit if told to, even after a crash
            g.mark_node(p, "frontier");
            g.label_edge(COORDINATOR, p, "yes");
        } else {
            write(&mut logs[p], "abort"); // a no vote may abort at once
            g.mark_node(p, "rejected");
            g.label_edge(COORDINATOR, p, "no");
        }
    }

    time += 1;
    t.set("time", time);
    let mut all_yes = true;
    for p in 1..=n {
        if votes[p - 1] == "silent" {
            all_yes = false;
        } else {
            g.inspect(p, COORDINATOR);
            if votes[p - 1] == "no" {
                all_yes = false;
            }
        }
    }
    let mut missing = Vec::new();
    for p in 1..=n {
        if votes[p - 1] == "silent" {
            missing.push(g.label(p).to_string());
        }
    }
    if !missing.is_empty() {
        time += timeout - 1;
        t.set("time", time);
        t.note(format!("No vote from {} after {timeout} ticks: the coordinator times out and aborts", join(&missing)));
    }
    let mut decision = if all_yes { "commit" } else { "abort" };

    // Phase 2: the decision. Writing it to the coordinator's log is the point of no return.
    if crash == "before-decision" {
        time = coordinator_down(g, votes, time, downtime, t);
        decision = "abort"; // nothing in the log: presume abort
        t.note("The coordinator's log has no decision, so it aborts: no one can have committed yet");
    }
    write(&mut logs[COORDINATOR], decision);
    t.note(format!("The coordinator logs {decision}: from now on the outcome is fixed, whatever fails"));
    if crash == "after-decision" {
        time = coordinator_down(g, votes, time, downtime, t);
        t.note(format!("The coordinator's log says {decision}: it sends the decision again"));
    }
    time += 1;
    t.set("time", time);
    for p in 1..=n {
        if votes[p - 1] == "silent" {
            continue; // it will ask the coordinator when it restarts
        }
        g.label_edge(COORDINATOR, p, decision);
        if votes[p - 1] == "yes" {
            write(&mut logs[p], decision);
            g.mark_node(p, if decision == "commit" { "done" } else { "rejected" });
        }
    }

    time += 1;
    t.set("time", time);
    for p in 1..=n {
        if votes[p - 1] != "silent" {
            g.label_edge(COORDINATOR, p, "ack");
            g.inspect(p, COORDINATOR);
        }
    }
    write(&mut logs[COORDINATOR], "end"); // every live participant knows: the record can be forgotten
    g.mark_node(COORDINATOR, if decision == "commit" { "done" } else { "rejected" });
    decision.to_string()
}

pub fn run(input: &Json, t: &Tracer) {
    t.legend("active", "Coordinating");
    t.legend("frontier", "Prepared");
    t.legend("done", "Committed");
    t.legend("rejected", "Aborted");
    t.legend("pivot", "Down");
    let g = t.graph("network", &input["graph"]);
    let votes = input["votes"].as_string_vec();
    two_phase_commit(&g, &votes, input["timeout"].as_i64(), input["crash"].as_str(), input["downtime"].as_i64(), t);
}
