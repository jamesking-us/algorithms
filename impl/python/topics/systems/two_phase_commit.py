"""Two-phase commit: a coordinator makes every participant of a distributed transaction commit, or
every one abort. In the first phase it asks each to prepare; a participant that can commit writes
"prepared" to its log and votes yes, and from then on may not decide alone. In the second phase the
coordinator commits if every vote was yes, aborts if any was no or never came, writes the decision
to its own log, and tells everyone."""

from algoviz import TracedGraph, TracedText, Tracer

COORDINATOR = 0  # node 0 of the graph; the participants are nodes 1 .. n


def write(log: TracedText, record: str) -> None:
    """Append a record to a log, which is forced to disk before anything else happens."""
    log.append(record if log.size() == 0 else " " + record)


def two_phase_commit(g: TracedGraph, votes: list[str], timeout: int, crash: str, downtime: int, t: Tracer) -> str:
    """Run one transaction and return the outcome, "commit" or "abort". votes[p] is how participant
    p + 1 answers the prepare request: "yes", "no", or "silent" (it has crashed). crash is when the
    coordinator crashes: "none", "before-decision" or "after-decision"; it is down for `downtime` ticks."""
    n = g.size() - 1
    logs = [t.text(f"{g.label(node)} log", "") for node in range(n + 1)]
    time = 0
    t.set("time", time)

    # Phase 1: prepare. Every participant must say whether it can commit.
    write(logs[COORDINATOR], "prepare")
    g.mark_node(COORDINATOR, "active")
    for p in range(1, n + 1):
        g.label_edge(COORDINATOR, p, "prepare")
    time += 1
    t.set("time", time)
    for p in range(1, n + 1):
        vote = votes[p - 1]
        if vote == "silent":
            g.mark_node(p, "pivot")  # crashed: the request is never answered
        elif vote == "yes":
            write(logs[p], "prepared")  # promise to commit if told to, even after a crash
            g.mark_node(p, "frontier")
            g.label_edge(COORDINATOR, p, "yes")
        else:
            write(logs[p], "abort")  # a no vote may abort at once
            g.mark_node(p, "rejected")
            g.label_edge(COORDINATOR, p, "no")

    time += 1
    t.set("time", time)
    all_yes = True
    for p in range(1, n + 1):
        if votes[p - 1] == "silent":
            all_yes = False
        else:
            g.inspect(p, COORDINATOR)
            if votes[p - 1] == "no":
                all_yes = False
    missing = [g.label(p) for p in range(1, n + 1) if votes[p - 1] == "silent"]
    if missing:
        time += timeout - 1
        t.set("time", time)
        t.note(f"No vote from {', '.join(missing)} after {timeout} ticks: the coordinator times out and aborts")
    decision = "commit" if all_yes else "abort"

    # Phase 2: the decision. Writing it to the coordinator's log is the point of no return.
    if crash == "before-decision":
        time = coordinator_down(g, votes, time, downtime, t)
        decision = "abort"  # nothing in the log: presume abort
        t.note("The coordinator's log has no decision, so it aborts: no one can have committed yet")
    write(logs[COORDINATOR], decision)
    t.note(f"The coordinator logs {decision}: from now on the outcome is fixed, whatever fails")
    if crash == "after-decision":
        time = coordinator_down(g, votes, time, downtime, t)
        t.note(f"The coordinator's log says {decision}: it sends the decision again")
    time += 1
    t.set("time", time)
    for p in range(1, n + 1):
        if votes[p - 1] == "silent":
            continue  # it will ask the coordinator when it restarts
        g.label_edge(COORDINATOR, p, decision)
        if votes[p - 1] == "yes":
            write(logs[p], decision)
            g.mark_node(p, "done" if decision == "commit" else "rejected")

    time += 1
    t.set("time", time)
    for p in range(1, n + 1):
        if votes[p - 1] != "silent":
            g.label_edge(COORDINATOR, p, "ack")
            g.inspect(p, COORDINATOR)
    write(logs[COORDINATOR], "end")  # every live participant knows: the record can be forgotten
    g.mark_node(COORDINATOR, "done" if decision == "commit" else "rejected")
    return decision


def coordinator_down(g: TracedGraph, votes: list[str], time: int, downtime: int, t: Tracer) -> int:
    """The coordinator crashes and restarts `downtime` ticks later. Return the time it restarts."""
    g.mark_node(COORDINATOR, "pivot")
    waiting = [g.label(p) for p in range(1, g.size()) if votes[p - 1] == "yes"]
    if waiting:
        t.note(f"The coordinator is down. {', '.join(waiting)} voted yes, so they may neither commit nor abort "
               "on their own: they block, holding their locks")
    time += downtime
    t.set("time", time)
    g.mark_node(COORDINATOR, "active")
    return time


def run(input: dict, t: Tracer) -> None:
    t.legend("active", "Coordinating")
    t.legend("frontier", "Prepared")
    t.legend("done", "Committed")
    t.legend("rejected", "Aborted")
    t.legend("pivot", "Down")
    g = t.graph("network", input["graph"])
    two_phase_commit(g, input["votes"], input["timeout"], input["crash"], input["downtime"], t)
