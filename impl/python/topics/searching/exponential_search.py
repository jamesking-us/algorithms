"""Exponential search: double a bound until it reaches the target, then binary search."""

from algoviz import TracedArray, Tracer


def exponential_search(a: TracedArray, t: Tracer, target: int) -> int:
    """Return an index of target in the sorted array a, or -1 if it is absent."""
    t.set("target", target)
    n = a.size()
    bound = 1
    a.pointer("bound", bound)
    while bound < n and a.get(bound) < target:
        bound *= 2
        a.pointer("bound", bound)
    a.pointer("bound", -1)
    return binary_search(a, t, target, bound // 2, min(bound, n - 1))


def binary_search(a: TracedArray, t: Tracer, target: int, lo: int, hi: int) -> int:
    """Return an index of target within a[lo .. hi], or -1 if it is absent."""
    a.range("search", lo, hi)
    a.pointer("lo", lo)
    a.pointer("hi", hi)
    while lo <= hi:
        mid = lo + (hi - lo) // 2
        a.pointer("mid", mid)
        value = a.get(mid)
        if value == target:
            a.mark(mid, "path")
            return mid
        if value < target:
            lo = mid + 1
            a.pointer("lo", lo)
        else:
            hi = mid - 1
            a.pointer("hi", hi)
        a.range("search", lo, hi)
    a.pointer("mid", -1)
    t.note("The search range is empty: the target is not in the array")
    return -1


def run(input: dict, t: Tracer) -> None:
    exponential_search(t.array("a", input["values"]), t, input["target"])
