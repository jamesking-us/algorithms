"""Lamport clocks: every process keeps a counter. It ticks the counter at each of its events, stamps
the counter on every message it sends, and on receiving a message sets the counter past both its
own value and the stamp. If one event happened before another, its clock is smaller; the converse
does not hold, and the queries at the end show why."""

from algoviz import TracedPlane, Tracer

CLOCK = 0  # the column of the clocks table
STAMP = 0  # the column of the messages table


def name(k: int) -> str:
    """Events are named a, b, c, ... in the order they happen."""
    return chr(ord("a") + k)


def lamport(processes: list[str], events: list[list], timeline: TracedPlane, t: Tracer) -> list[int]:
    """Run the events in order and return the clock value of each. An event is ["local", p],
    ["send", p, q] (a message from p to q) or ["receive", q, m] (q receives message m, numbered
    from 0 in the order the messages were sent). Time runs to the right on the timeline; each
    process is a line, the first at the top. Point q is the name of process q, and point p + k
    is event k."""
    p = len(processes)
    n = len(events)
    sends = [event for event in events if event[0] == "send"]
    clocks = t.table("clocks", processes, ["clock"])
    messages = t.table("messages", [f"m{m + 1} {processes[s[1]]} to {processes[s[2]]}" for m, s in enumerate(sends)],
                       ["stamp"])
    for q in range(p):
        clocks.set(q, CLOCK, 0)
        timeline.add(0, p - q, processes[q], "diamond")
        timeline.extend(processes[q], 0, p - q)

    clock_of = [0] * n
    sent_by = []  # the event that sent each message
    for k in range(n):
        kind = events[k][0]
        q = events[k][1]
        if kind == "receive":
            m = events[k][2]
            stamp = messages.get(m, STAMP)
            local = clocks.get(q, CLOCK)
            clock = max(local, stamp) + 1  # jump past everything the sender had seen
        else:
            clock = clocks.get(q, CLOCK) + 1  # a local event or a send: just tick
        clocks.set(q, CLOCK, clock)
        clock_of[k] = clock
        timeline.extend(processes[q], k + 1, p - q)
        timeline.add(k + 1, p - q, f"{name(k)}:{clock}")
        if kind == "send":
            m = len(sent_by)
            sent_by.append(k)
            messages.set(m, STAMP, clock)  # the message carries the sender's clock
            messages.mark(m, STAMP, "frontier")
        elif kind == "receive":
            m = events[k][2]
            sender = events[sent_by[m]][1]
            timeline.path(f"m{m + 1}", [(sent_by[m] + 1, p - sender), (k + 1, p - q)], state="path")
            messages.mark(m, STAMP, "done")
    for q in range(p):
        timeline.extend(processes[q], n + 1, p - q)
    return clock_of


def happened_before(p: int, events: list[list], k: int) -> list[int]:
    """The events that happened before event k, in order: those reached by walking back along
    each process's line and from every receive to its send."""
    sent_by = []
    previous = [-1] * len(events)  # the event before on the same process
    last = [-1] * p
    for e in range(len(events)):
        if events[e][0] == "send":
            sent_by.append(e)
        previous[e] = last[events[e][1]]
        last[events[e][1]] = e
    seen = [False] * len(events)
    stack = [k]
    while stack:
        e = stack.pop()
        before = [previous[e]]
        if events[e][0] == "receive":
            before.append(sent_by[events[e][2]])
        for b in before:
            if b >= 0 and not seen[b]:
                seen[b] = True
                stack.append(b)
    return [e for e in range(len(events)) if seen[e]]


def compare(timeline: TracedPlane, p: int, events: list[list], clock_of: list[int], a: int, b: int, t: Tracer) -> bool:
    """Show everything that happened before event b, then say whether event a (earlier in the
    run) is among it. Return whether a happened before b."""
    past = happened_before(p, events, b)
    if past:
        timeline.mark_all([p + e for e in past], "visited")
    timeline.mark(p + b, "target")
    timeline.mark(p + a, "pivot")
    before = a in past
    ca = clock_of[a]
    cb = clock_of[b]
    if before:
        t.note(f"{name(a)} happened before {name(b)}, so its clock is smaller: {ca} < {cb}")
    elif ca < cb:
        t.note(f"{name(a)} and {name(b)} are concurrent: no chain of messages joins them, yet {ca} < {cb}. "
               "A smaller clock does not mean happened before")
    else:
        t.note(f"{name(a)} and {name(b)} are concurrent, and {ca} >= {cb} alone proves that "
               f"{name(a)} did not happen before {name(b)}")
    shown = past + [b] if before else past + [a, b]
    timeline.mark_all([p + e for e in sorted(shown)], "idle")
    return before


def run(input: dict, t: Tracer) -> None:
    t.legend("frontier", "In flight")
    t.legend("done", "Delivered")
    t.legend("path", "Message")
    t.legend("visited", "Happened before")
    t.legend("pivot", "First event")
    t.legend("target", "Second event")
    processes = input["processes"]
    events = input["events"]
    p = len(processes)
    timeline = t.plane("timeline", {"x_min": 0, "x_max": len(events) + 1, "y_min": 0, "y_max": p + 1,
                                    "x_label": "time"})
    clock_of = lamport(processes, events, timeline, t)
    for a, b in input["queries"]:
        compare(timeline, p, events, clock_of, a, b, t)
