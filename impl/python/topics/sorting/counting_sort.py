"""Counting sort: sort small non-negative integers without comparing them."""

from algoviz import TracedArray, Tracer


def counting_sort(a: TracedArray, t: Tracer, k: int) -> None:
    """Sort a, whose values must all be integers in 0..k."""
    n = a.size()
    count = t.array("count", [0] * (k + 1))
    output = t.array("output", [0] * n)

    t.note("Count how many times each value occurs")
    for i in range(n):
        v = a.get(i)
        count.set(v, count.get(v) + 1)

    t.note("Turn each count into the position where that value's block starts")
    start = 0
    for v in range(k + 1):
        occurrences = count.get(v)
        count.set(v, start)
        start += occurrences

    t.note("Place each value at the next free position of its block")
    for i in range(n):
        v = a.get(i)
        position = count.get(v)
        output.set(position, v)
        output.mark(position, "done")
        count.set(v, position + 1)

    t.note("Copy the sorted values back")
    for i in range(n):
        a.set(i, output.get(i))
        a.mark(i, "done")


def run(input: dict, t: Tracer) -> None:
    values = input["values"]
    counting_sort(t.array("a", values), t, max(values, default=0))
