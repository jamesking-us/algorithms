"""Gnome sort: one position that steps forward past values in order and steps back after each swap."""

from algoviz import TracedArray, Tracer


def gnome_sort(a: TracedArray) -> None:
    n = a.size()
    pos = 0  # a[0..pos-1] is always sorted
    furthest = 0  # the furthest the gnome has been: a[furthest] is the value joining the sorted part
    while pos < n:
        a.pointer("gnome", pos)
        if pos > furthest:
            furthest = pos
            a.range("prefix", 0, furthest)
        if pos == 0 or not a.less(pos, pos - 1):
            pos += 1  # in order with its left neighbour: step forward
        else:
            a.swap(pos - 1, pos)
            pos -= 1  # out of order: swap, and step back to look at the value again
    a.pointer("gnome", -1)
    a.range("prefix", 0, -1)
    for i in range(n):
        a.mark(i, "done")


def run(input: dict, t: Tracer) -> None:
    gnome_sort(t.array("a", input["values"]))
