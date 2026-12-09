"""Unbounded knapsack: the most valuable load that fits, when every item can be taken as often as you like."""

from algoviz import TracedArray, Tracer


def unbounded_knapsack(weights: TracedArray, values: TracedArray, capacity: int, t: Tracer) -> list[int]:
    """Return the items, by index and with repeats, of a most valuable load whose total weight fits in capacity."""
    n = weights.size()
    best = t.array("best", [0] * (capacity + 1))  # best[c]: the most value that fits in capacity c

    for c in range(1, capacity + 1):
        best.pointer("capacity", c)
        top = 0  # leave the knapsack empty
        for k in range(n):
            weight = weights.get(k)
            if weight <= c:
                rest = best.get(c - weight)  # fill what is left after one copy of item k
                value = values.get(k)
                if rest + value > top:
                    top = rest + value
        best.set(c, top)
    best.pointer("capacity", -1)
    t.set("best value", best.peek(capacity))

    # Walk back: at each capacity find an item whose copy, added to the best for what remains, gives the best.
    taken = []
    c = capacity
    while c > 0:
        found = -1
        for k in range(n):
            weight = weights.peek(k)
            if weight <= c and best.peek(c - weight) + values.peek(k) == best.peek(c):
                found = k
                break
        if found == -1:
            break  # nothing fits in what is left
        best.mark(c, "path")
        weights.mark(found, "path")
        values.mark(found, "path")
        taken.append(found)
        c -= weights.peek(found)
    if c > 0:
        t.set("left empty", c)
    t.set("items", ", ".join(str(k) for k in taken))
    return taken


def run(input: dict, t: Tracer) -> None:
    weights = t.array("weights", input["weights"])
    values = t.array("values", input["values"])
    unbounded_knapsack(weights, values, input["capacity"], t)
