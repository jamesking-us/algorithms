"""Binary search: halve a sorted range until the target is found or nothing is left."""

from algoviz import TracedArray, Tracer


def binary_search(a: TracedArray, t: Tracer, target: int) -> int:
    """Return an index of target in the sorted array a, or -1 if it is absent."""
    t.set("target", target)
    lo, hi = 0, a.size() - 1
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
    binary_search(t.array("a", input["values"]), t, input["target"])
