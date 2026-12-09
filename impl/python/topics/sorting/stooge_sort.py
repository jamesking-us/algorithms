"""Stooge sort: sort the first two thirds, then the last two thirds, then the first two thirds again."""

from algoviz import TracedArray, Tracer


def stooge_sort(a: TracedArray, t: Tracer) -> None:
    if a.size() > 0:
        sort(a, t, 0, a.size() - 1)
    a.range("part", 0, -1)
    for i in range(a.size()):
        a.mark(i, "done")


def sort(a: TracedArray, t: Tracer, lo: int, hi: int) -> None:
    """Sort a[lo..hi]."""
    t.enter("sort", lo=lo, hi=hi)
    a.range("part", lo, hi)
    if a.less(hi, lo):
        a.swap(lo, hi)
    if hi - lo + 1 > 2:
        third = (hi - lo + 1) // 3
        sort(a, t, lo, hi - third)  # first two thirds
        sort(a, t, lo + third, hi)  # last two thirds: the largest third is now in place
        sort(a, t, lo, hi - third)  # first two thirds again
    t.exit()


def run(input: dict, t: Tracer) -> None:
    stooge_sort(t.array("a", input["values"]), t)
