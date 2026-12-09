"""Sliding window: the largest sum of k consecutive values, in one pass."""

from algoviz import TracedArray, Tracer


def max_window_sum(a: TracedArray, t: Tracer, k: int) -> int:
    """Return the largest sum of any k consecutive values. Requires 1 <= k <= a.size()."""
    t.set("k", k)
    a.range("window", 0, k - 1)
    total = 0
    for i in range(k):
        total += a.get(i)
    t.set("sum", total)
    best, best_start = total, 0
    t.set("best", best)
    a.pointer("best", best_start)

    for right in range(k, a.size()):
        left = right - k + 1
        total += a.get(right)  # this value enters the window
        total -= a.get(left - 1)  # this value leaves it
        a.range("window", left, right)
        t.set("sum", total)
        if total > best:
            best, best_start = total, left
            t.set("best", best)
            a.pointer("best", best_start)

    a.range("window", best_start, best_start + k - 1)
    for i in range(best_start, best_start + k):
        a.mark(i, "path")
    return best


def run(input: dict, t: Tracer) -> None:
    max_window_sum(t.array("a", input["values"]), t, input["k"])
