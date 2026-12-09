"""Kadane's algorithm: the contiguous run of values with the largest sum, in one pass."""

from algoviz import TracedArray, Tracer


def max_subarray(a: TracedArray, t: Tracer) -> tuple[int, int, int]:
    """Return (lo, hi, total): a[lo..hi] has the largest sum of any non-empty run in a."""
    a.pointer("i", 0)
    current = a.get(0)  # the largest sum of a run that ends exactly at i
    start = 0  # where that run begins
    a.pointer("start", start)
    t.set("current sum", current)
    best = current
    lo, hi = 0, 0
    a.range("best window", lo, hi)
    t.set("best sum", best)

    for i in range(1, a.size()):
        a.pointer("i", i)
        x = a.get(i)
        if current < 0:
            current = x  # a run that sums to less than nothing is not worth extending
            start = i
            a.pointer("start", start)
        else:
            current += x
        t.set("current sum", current)
        if current > best:
            best = current
            lo, hi = start, i
            a.range("best window", lo, hi)
            t.set("best sum", best)
    return lo, hi, best


def run(input: dict, t: Tracer) -> None:
    max_subarray(t.array("a", input["values"]), t)
