"""Boyer-Moore majority vote: one candidate and one counter find the value held by more than half."""

from algoviz import TracedArray, Tracer


def majority(a: TracedArray, t: Tracer) -> int:
    """Return the value that fills more than half of a, or -1 if there is none. Values are >= 0."""
    # Pass 1: each value votes for the candidate or against it; a new candidate starts at zero votes.
    candidate, count, held = -1, 0, -1
    for i in range(a.size()):
        a.pointer("i", i)
        value = a.get(i)
        if count == 0:
            if held >= 0:
                a.mark(held, "idle")
            candidate, held = value, i
            a.mark(held, "pivot")
            t.set("candidate", candidate)
        if value == candidate:
            count += 1
        else:
            count -= 1
        t.set("count", count)
    a.pointer("i", -1)

    # Pass 2: the survivor is the only possible majority. Count it to be sure.
    occurrences = 0
    for i in range(a.size()):
        a.pointer("i", i)
        if a.get(i) == candidate:
            occurrences += 1
            a.mark(i, "target")
            t.set("occurrences", occurrences)
        else:
            a.mark(i, "rejected")
    a.pointer("i", -1)
    if 2 * occurrences > a.size():
        t.set("majority", candidate)
        return candidate
    t.note("The candidate fills only half or less: there is no majority")
    return -1


def run(input: dict, t: Tracer) -> None:
    majority(t.array("a", input["values"]), t)
