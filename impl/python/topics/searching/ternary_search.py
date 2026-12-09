"""Ternary search: find the peak of values that rise and then fall."""

from algoviz import TracedArray, Tracer


def ternary_search(a: TracedArray) -> int:
    """Return the index of the maximum of a unimodal array.

    The values must strictly increase up to the maximum and strictly decrease after it
    (either side may be empty). Requires a.size() >= 1.
    """
    lo, hi = 0, a.size() - 1
    a.range("search", lo, hi)
    while lo < hi:
        third = (hi - lo) // 3
        m1, m2 = lo + third, hi - third
        a.pointer("m1", m1)
        a.pointer("m2", m2)
        if a.less(m1, m2):
            lo = m1 + 1  # still rising at m1: the peak is to its right
        else:
            hi = m2 - 1  # already falling at m2: the peak is to its left
        a.range("search", lo, hi)
    a.pointer("m1", -1)
    a.pointer("m2", -1)
    a.mark(lo, "path")
    return lo


def run(input: dict, t: Tracer) -> None:
    ternary_search(t.array("a", input["values"]))
