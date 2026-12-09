"""Vector clocks: every process keeps one counter per process. It ticks its own entry at each of its
events, stamps the whole vector on every message, and on receiving a message takes the larger of
each pair of entries before ticking. Comparing two events' vectors entry by entry then tells
exactly whether one happened before the other or the two are concurrent."""

from algoviz import TracedGrid, TracedPlane, Tracer


def name(k: int) -> str:
    """Events are named a, b, c, ... in the order they happen."""
    return chr(ord("a") + k)


def vector_clocks(processes: list[str], events: list[list], timeline: TracedPlane, t: Tracer) -> TracedGrid:
    """Run the events in order and return the table of each event's vector. An event is
    ["local", p], ["send", p, q] (a message from p to q) or ["receive", q, m] (q receives message m,
    numbered from 0 in the order the messages were sent). Time runs to the right on the timeline;
    each process is a line, the first at the top."""
    p = len(processes)
    n = len(events)
    sends = [event for event in events if event[0] == "send"]
    clocks = t.table("clocks", processes, processes)  # row q is process q's vector
    messages = t.table("messages", [f"m{m + 1} {processes[s[1]]} to {processes[s[2]]}" for m, s in enumerate(sends)],
                       processes)
    vectors = t.table("vectors", [f"{name(k)} at {processes[events[k][1]]}" for k in range(n)], processes)
    for q in range(p):
        for r in range(p):
            clocks.set(q, r, 0)
        timeline.add(0, p - q, processes[q], "diamond")
        timeline.extend(processes[q], 0, p - q)

    sent_by = []  # the event that sent each message
    for k in range(n):
        kind = events[k][0]
        q = events[k][1]
        if kind == "receive":
            m = events[k][2]
            for r in range(p):
                stamp = messages.get(m, r)
                own = clocks.get(q, r)
                if stamp > own:
                    clocks.set(q, r, stamp)  # learn what the sender knew
            for r in range(p):
                messages.mark(m, r, "done")
        own = clocks.get(q, q)
        clocks.set(q, q, own + 1)  # every event ticks the process's own entry
        for r in range(p):
            vectors.set(k, r, clocks.value(q, r))
        timeline.extend(processes[q], k + 1, p - q)
        timeline.add(k + 1, p - q, name(k))
        if kind == "send":
            m = len(sent_by)
            sent_by.append(k)
            for r in range(p):
                messages.set(m, r, clocks.value(q, r))  # the message carries the whole vector
            for r in range(p):
                messages.mark(m, r, "frontier")
        elif kind == "receive":
            m = events[k][2]
            sender = events[sent_by[m]][1]
            timeline.path(f"m{m + 1}", [(sent_by[m] + 1, p - sender), (k + 1, p - q)], state="path")
    for q in range(p):
        timeline.extend(processes[q], n + 1, p - q)
    return vectors


def compare(vectors: TracedGrid, timeline: TracedPlane, p: int, a: int, b: int, t: Tracer) -> int:
    """Compare the vectors of events a and b entry by entry. Return -1 if a happened before b, 1 if
    b happened before a, and 0 if they are concurrent (or the same event)."""
    timeline.mark_all([p + a, p + b], "active")
    smaller = 0  # entries where a's vector is smaller
    larger = 0  # entries where a's vector is larger
    for r in range(p):
        va = vectors.get(a, r)
        vb = vectors.get(b, r)
        vectors.mark(b, r, "active")
        if va < vb:
            smaller += 1
            vectors.mark(a, r, "target")
        elif va > vb:
            larger += 1
            vectors.mark(a, r, "rejected")
        else:
            vectors.mark(a, r, "pivot")
    if smaller > 0 and larger == 0:
        t.note(f"No entry of {name(a)} is larger and at least one is smaller: {name(a)} happened before {name(b)}")
        result = -1
    elif larger > 0 and smaller == 0:
        t.note(f"No entry of {name(a)} is smaller and at least one is larger: {name(b)} happened before {name(a)}")
        result = 1
    else:
        t.note(f"{name(a)} is smaller in one entry and larger in another: {name(a)} and {name(b)} are concurrent")
        result = 0
    for r in range(p):
        vectors.mark(a, r, "idle")
        vectors.mark(b, r, "idle")
    timeline.mark_all([p + a, p + b], "idle")
    return result


def run(input: dict, t: Tracer) -> None:
    t.legend("frontier", "In flight")
    t.legend("done", "Delivered")
    t.legend("path", "Message")
    t.legend("active", "Compared")
    t.legend("target", "Smaller")
    t.legend("rejected", "Larger")
    t.legend("pivot", "Equal")
    processes = input["processes"]
    events = input["events"]
    p = len(processes)
    timeline = t.plane("timeline", {"x_min": 0, "x_max": len(events) + 1, "y_min": 0, "y_max": p + 1,
                                    "x_label": "time"})
    vectors = vector_clocks(processes, events, timeline, t)
    for a, b in input["queries"]:
        compare(vectors, timeline, p, a, b, t)
