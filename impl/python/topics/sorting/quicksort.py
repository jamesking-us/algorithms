"""Quicksort with Lomuto partitioning (last element as pivot)."""

from algoviz import TracedArray, Tracer


def quicksort(a: TracedArray, t: Tracer) -> None:
    sort(a, t, 0, a.size() - 1)


def sort(a: TracedArray, t: Tracer, lo: int, hi: int) -> None:
    t.enter("sort", lo=lo, hi=hi)
    a.range("subarray", lo, hi)
    if lo < hi:
        p = partition(a, lo, hi)
        sort(a, t, lo, p - 1)
        sort(a, t, p + 1, hi)
    elif lo == hi:
        a.mark(lo, "done")
    t.exit()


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
    quicksort(t.array("a", input["values"]), t)


def generate(prng) -> dict:
    """A random input, for cross-language fuzz testing."""
    return {"values": [prng.next_int(100) for _ in range(prng.next_int(24))]}
