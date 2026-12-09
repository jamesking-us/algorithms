"""Cocktail shaker sort: bubble sort with passes in both directions, so small values travel as fast as large ones."""

from algoviz import TracedArray, Tracer


def cocktail_shaker_sort(a: TracedArray, t: Tracer) -> None:
    start, end = 0, a.size() - 1  # everything outside start..end is in its final position
    passes = 0
    while start < end:
        a.range("unsorted", start, end)
        swapped = False
        for j in range(start, end):  # left to right: carry the largest value to the end
            if a.less(j + 1, j):
                a.swap(j, j + 1)
                swapped = True
        a.mark(end, "done")
        end -= 1
        passes += 1
        t.set("passes", passes)
        if not swapped or start == end:
            break

        a.range("unsorted", start, end)
        swapped = False
        for j in range(end, start, -1):  # right to left: carry the smallest value to the start
            if a.less(j, j - 1):
                a.swap(j - 1, j)
                swapped = True
        a.mark(start, "done")
        start += 1
        passes += 1
        t.set("passes", passes)
        if not swapped:
            break
    a.range("unsorted", 0, -1)
    for i in range(start, end + 1):  # no swap in the last pass: the rest is in order too
        a.mark(i, "done")


def run(input: dict, t: Tracer) -> None:
    cocktail_shaker_sort(t.array("a", input["values"]), t)
