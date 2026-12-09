"""Odd-even transposition sort: phases that compare disjoint neighbouring pairs, alternately starting at 0 and at 1."""

from algoviz import TracedArray, Tracer


def odd_even_sort(a: TracedArray, t: Tracer) -> None:
    n = a.size()
    quiet = 0  # phases in a row without a swap: after two, every neighbouring pair is in order
    for phase in range(n):  # n phases always suffice
        first = phase % 2  # pairs (0,1), (2,3), ... then (1,2), (3,4), ...
        t.set("phase", phase + 1)
        t.set("pairs", "(0,1), (2,3), ..." if first == 0 else "(1,2), (3,4), ...")
        swapped = False
        # The pairs of one phase share no position, so they could all be compared at the same time.
        for i in range(first, n - 1, 2):
            if a.less(i + 1, i):
                a.swap(i, i + 1)
                swapped = True
        quiet = 0 if swapped else quiet + 1
        if quiet == 2:
            break
    for i in range(n):
        a.mark(i, "done")


def run(input: dict, t: Tracer) -> None:
    odd_even_sort(t.array("a", input["values"]), t)
