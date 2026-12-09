"""Bubble sort, stopping early when a pass makes no swap."""

from algoviz import TracedArray, Tracer


def bubble_sort(a: TracedArray) -> None:
    end = a.size() - 1  # everything after `end` is in its final position
    swapped = True
    while end > 0 and swapped:
        swapped = False
        for j in range(end):
            if a.less(j + 1, j):
                a.swap(j, j + 1)
                swapped = True
        a.mark(end, "done")
        end -= 1
    for i in range(end, -1, -1):  # no swap in the last pass: the rest is in order too
        a.mark(i, "done")


def run(input: dict, t: Tracer) -> None:
    bubble_sort(t.array("a", input["values"]))
