"""Binary search on the answer: the smallest ship capacity that delivers every package in time."""

from algoviz import TracedArray, Tracer


def ships_in_time(weights: TracedArray, t: Tracer, capacity: int, days: int) -> bool:
    """Load packages in order, starting a new day whenever the next one would not fit.

    Return whether that takes at most `days` days. Every package must weigh at most `capacity`.
    """
    t.enter("ships_in_time", capacity=capacity)
    day, load, first = 1, 0, 0
    t.set("day", day)
    for i in range(weights.size()):
        weight = weights.get(i)
        if load + weight > capacity:  # does not fit: it goes on the next day
            day += 1
            load = 0
            first = i
            t.set("day", day)
            if day > days:
                weights.range("day", 1, 0)
                t.exit()
                return False
        load += weight
        weights.range("day", first, i)
    weights.range("day", 1, 0)
    t.exit()
    return True


def least_capacity(weights: TracedArray, t: Tracer, days: int) -> int:
    """Return the smallest capacity that ships every package, in order, within `days` days."""
    t.set("days", days)
    lo, hi = 0, 0
    for i in range(weights.size()):
        weight = weights.peek(i)
        lo = max(lo, weight)  # a ship must carry the heaviest package
        hi += weight  # carrying everything at once always works
    t.set("lo", lo)
    t.set("hi", hi)
    while lo < hi:
        capacity = lo + (hi - lo) // 2
        if ships_in_time(weights, t, capacity, days):
            hi = capacity  # works: the answer is this or smaller
            t.set("hi", hi)
        else:
            lo = capacity + 1  # too small: so is everything below it
            t.set("lo", lo)
    t.set("day", None)
    t.set("answer", lo)
    return lo


def run(input: dict, t: Tracer) -> None:
    least_capacity(t.array("weights", input["weights"]), t, input["days"])
