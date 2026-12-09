"""Subset sum: can some of the numbers be chosen so that they add up to the target?"""

from algoviz import Tracer


def subset_sum(values: list[int], target: int, t: Tracer) -> list[int] | None:
    """Return the indices of values that add up to target, or None if no subset does."""
    n = len(values)
    dp = t.table("dp", ["none"] + [str(v) for v in values], [str(s) for s in range(target + 1)])
    dp.set(0, 0, 1)  # choosing nothing adds up to 0
    for s in range(1, target + 1):
        dp.set(0, s, 0)

    for i in range(1, n + 1):
        value = values[i - 1]
        for s in range(target + 1):
            reachable = dp.get(i - 1, s)  # without this number
            if reachable == 0 and value <= s:
                reachable = dp.get(i - 1, s - value)  # with this number
            dp.set(i, s, reachable)

    if dp.value(n, target) == 0:
        t.note("No subset adds up to the target")
        return None

    # Walk back from the corner: a number is needed only where the cell above holds 0.
    chosen = []
    s = target
    for i in range(n, 0, -1):
        if dp.value(i - 1, s) == 1:
            dp.mark(i, s, "visited")
        else:
            dp.mark(i, s, "path")
            chosen.append(i - 1)
            s -= values[i - 1]
    chosen.reverse()
    return chosen


def run(input: dict, t: Tracer) -> None:
    subset_sum(input["values"], input["target"], t)
