"""Quickselect: the value that sorting would put at index k, without sorting everything."""

from algoviz import TracedArray, Tracer


def quickselect(a: TracedArray, t: Tracer, k: int) -> int:
    """Return the k-th smallest value, counting from k = 0 for the minimum.

    Rearranges a so that the answer is at index k. Requires 0 <= k < a.size().
    """
    t.set("k", k)
    a.pointer("k", k)
    lo, hi = 0, a.size() - 1
    while lo < hi:
        a.range("search", lo, hi)
        p = partition(a, lo, hi)
        if p == k:
            break
        if k < p:
            hi = p - 1
        else:
            lo = p + 1
    a.range("search", k, k)
    answer = a.get(k)
    a.mark(k, "path")
    return answer


def partition(a: TracedArray, lo: int, hi: int) -> int:
    """Move everything smaller than the pivot to its left; return the pivot's index."""
    a.mark(hi, "pivot")
    i = lo
    for j in range(lo, hi):
        if a.less(j, hi):
            a.swap(i, j)
            i += 1
    a.swap(i, hi)
    a.mark(i, "done")
    return i


def run(input: dict, t: Tracer) -> None:
    quickselect(t.array("a", input["values"]), t, input["k"])
