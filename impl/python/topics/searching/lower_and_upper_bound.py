"""Lower and upper bound: where a run of equal values starts and ends in a sorted array."""

from algoviz import TracedArray, Tracer


def lower_bound(a: TracedArray, target: int) -> int:
    """Return the first index whose value is not less than target (a.size() if none)."""
    lo, hi = 0, a.size()
    a.range("search", lo, hi - 1)
    a.pointer("lo", lo)
    a.pointer("hi", hi)
    while lo < hi:
        mid = lo + (hi - lo) // 2
        a.pointer("mid", mid)
        if a.get(mid) < target:
            lo = mid + 1
            a.pointer("lo", lo)
        else:
            hi = mid
            a.pointer("hi", hi)
        a.range("search", lo, hi - 1)
    a.pointer("mid", -1)
    return lo


def upper_bound(a: TracedArray, target: int) -> int:
    """Return the first index whose value is greater than target (a.size() if none)."""
    lo, hi = 0, a.size()
    a.range("search", lo, hi - 1)
    a.pointer("lo", lo)
    a.pointer("hi", hi)
    while lo < hi:
        mid = lo + (hi - lo) // 2
        a.pointer("mid", mid)
        if a.get(mid) <= target:
            lo = mid + 1
            a.pointer("lo", lo)
        else:
            hi = mid
            a.pointer("hi", hi)
        a.range("search", lo, hi - 1)
    a.pointer("mid", -1)
    return lo


def equal_range(a: TracedArray, t: Tracer, target: int) -> tuple[int, int]:
    """Return (lower, upper): the values equal to target are exactly a[lower .. upper-1]."""
    t.set("target", target)
    t.note("Lower bound: find the first value that is not less than the target")
    lower = lower_bound(a, target)
    a.pointer("lower", lower)
    t.note("Upper bound: find the first value that is greater than the target")
    upper = upper_bound(a, target)
    a.pointer("upper", upper)
    a.pointer("lo", -1)
    a.pointer("hi", -1)
    t.set("count", upper - lower)
    for i in range(lower, upper):
        a.mark(i, "path")
    if lower == upper:
        t.note("The target is absent: both bounds are the position where it would be inserted")
    return lower, upper


def run(input: dict, t: Tracer) -> None:
    equal_range(t.array("a", input["values"]), t, input["target"])
