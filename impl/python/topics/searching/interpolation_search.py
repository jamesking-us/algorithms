"""Interpolation search: guess where the target is from the values at the two ends."""

from algoviz import TracedArray, Tracer


def interpolation_search(a: TracedArray, t: Tracer, target: int) -> int:
    """Return an index of target in the sorted array a, or -1 if it is absent."""
    t.set("target", target)
    lo, hi = 0, a.size() - 1
    a.range("search", lo, hi)
    a.pointer("lo", lo)
    a.pointer("hi", hi)
    while lo <= hi:
        low = a.get(lo)
        high = a.get(hi)
        if target < low or target > high:
            break
        if low == high:
            probe = lo  # every value left equals the target; also avoids dividing by zero
        else:
            probe = lo + (target - low) * (hi - lo) // (high - low)
        a.pointer("probe", probe)
        value = a.get(probe)
        if value == target:
            a.mark(probe, "path")
            return probe
        if value < target:
            lo = probe + 1
            a.pointer("lo", lo)
        else:
            hi = probe - 1
            a.pointer("hi", hi)
        a.range("search", lo, hi)
    a.pointer("probe", -1)
    t.note("The target is outside the values that remain: it is not in the array")
    return -1


def run(input: dict, t: Tracer) -> None:
    interpolation_search(t.array("a", input["values"]), t, input["target"])
