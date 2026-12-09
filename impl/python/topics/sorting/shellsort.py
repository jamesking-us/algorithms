"""Shellsort with Knuth's gap sequence (..., 40, 13, 4, 1)."""

from algoviz import TracedArray, Tracer


def shellsort(a: TracedArray, t: Tracer) -> None:
    n = a.size()
    gap = 1
    while gap < n // 3:
        gap = 3 * gap + 1  # 1, 4, 13, 40, ...
    while gap >= 1:
        t.set("gap", gap)
        # Insertion sort, but comparing and swapping values `gap` positions apart.
        for i in range(gap, n):
            j = i
            while j >= gap and a.less(j, j - gap):
                a.swap(j - gap, j)
                j -= gap
        gap //= 3
    for i in range(n):
        a.mark(i, "done")


def run(input: dict, t: Tracer) -> None:
    shellsort(t.array("a", input["values"]), t)
