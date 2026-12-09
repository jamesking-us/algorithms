"""Cycle sort: write every value straight into its final place, following the cycles of the permutation."""

from algoviz import TracedArray, Tracer


def cycle_sort(a: TracedArray, t: Tracer) -> None:
    n = a.size()
    item = t.array("item", [0])  # the value in hand, on its way to its place
    item.extent(0, 1)  # empty for now
    writes = 0  # writes into a
    t.set("writes", writes)
    for start in range(n - 1):
        value = a.get(start)
        place = find_place(a, start, value)
        if place == start:
            a.mark(start, "done")  # already where it belongs
            continue
        item.set(0, value)
        a.mark(start, "active")  # its slot is free until the cycle comes back round to it
        while True:
            displaced = a.get(place)
            while displaced == value:  # a copy is already there: step past it, so each copy gets a slot
                place += 1
                a.pointer("place", place)
                displaced = a.get(place)
            a.set(place, value)
            a.mark(place, "done")
            writes += 1
            t.set("writes", writes)
            if place == start:
                item.extent(0, 1)  # the cycle is closed: nothing left in hand
                break
            value = displaced
            item.set(0, value)
            place = find_place(a, start, value)
    a.pointer("place", -1)
    if n > 0:
        a.mark(n - 1, "done")  # the one value left is the largest


def find_place(a: TracedArray, start: int, value: int) -> int:
    """The final position of `value`: `start` plus the number of smaller values after `start`."""
    place = start
    for i in range(start + 1, a.size()):
        if a.get(i) < value:
            place += 1
    a.pointer("place", place)
    return place


def run(input: dict, t: Tracer) -> None:
    cycle_sort(t.array("a", input["values"]), t)
