"""0/1 knapsack: the most valuable set of items that fits, where each item is taken or left."""

from algoviz import Tracer


def knapsack(weights: list[int], values: list[int], capacity: int, t: Tracer) -> list[int]:
    """Return the indices of a most valuable set of items whose total weight fits in capacity."""
    n = len(weights)
    row_labels = ["none"] + [f"w{weights[k]} v{values[k]}" for k in range(n)]
    dp = t.table("dp", row_labels, [str(c) for c in range(capacity + 1)])
    for c in range(capacity + 1):
        dp.set(0, c, 0)  # with no items to choose from, the knapsack is worth nothing

    for i in range(1, n + 1):
        weight = weights[i - 1]
        value = values[i - 1]
        for c in range(capacity + 1):
            skip = dp.get(i - 1, c)
            if weight > c:
                dp.set(i, c, skip)  # the item does not fit
            else:
                rest = dp.get(i - 1, c - weight)
                dp.set(i, c, max(skip, rest + value))
    t.set("best value", dp.value(n, capacity))

    # Walk back from the corner: a value that differs from the one above means the item was taken.
    taken = []
    c = capacity
    for i in range(n, 0, -1):
        if dp.value(i, c) != dp.value(i - 1, c):
            dp.mark(i, c, "path")
            taken.append(i - 1)
            c -= weights[i - 1]
        else:
            dp.mark(i, c, "visited")
    taken.reverse()
    return taken


def run(input: dict, t: Tracer) -> None:
    knapsack(input["weights"], input["values"], input["capacity"], t)
