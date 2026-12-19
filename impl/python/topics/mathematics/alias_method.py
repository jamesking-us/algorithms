"""The alias method (Vose's version): rearrange n probabilities into n columns of equal height, each holding
at most two outcomes, so that a sample takes one uniform column and one biased coin, whatever n is.

Shares are kept exactly as integers: a weight w out of a total W becomes w * n, and a full column is W."""

import math

from algoviz import Prng, Tracer


def decimal(value: float) -> str:
    """The number to two decimal places without trailing zeros, written the same way in every language."""
    hundredths = math.floor(abs(value) * 100.0 + 0.5)
    text = str(hundredths // 100)
    if hundredths % 100 != 0:
        text += "." + str(hundredths % 100 // 10)
        if hundredths % 10 != 0:
            text += str(hundredths % 10)
    return "-" + text if value < 0.0 and hundredths > 0 else text


def bar(i: int, lo: float, hi: float) -> list[tuple[float, float]]:
    """The rectangle of column i from height lo to height hi."""
    return [(i + 0.1, lo), (i + 0.9, lo), (i + 0.9, hi), (i + 0.1, hi)]


def build(plane, labels: list[str], weights: list[int], t: Tracer) -> tuple[list[int], list[int], list[int], list[int]]:
    """Vose's construction. Returns, for each column, its own share (out of the total weight), its alias (or -1),
    and the plane points that stand for its own part and its alias part."""
    n = len(weights)
    total = sum(weights)
    scaled = [w * n for w in weights]  # the share of each outcome, times n: a full column is `total`
    own = [0] * n
    alias = [-1] * n
    own_point = [-1] * n
    alias_point = [-1] * n
    small = t.symbol_stack("small")
    large = t.symbol_stack("large")
    for i in range(n):
        plane.path(labels[i], bar(i, 0.0, scaled[i] / total), True, "frontier" if scaled[i] < total else "visited", True)
    for i in range(n):
        if scaled[i] < total:
            small.push(labels[i])
        else:
            large.push(labels[i])
    t.note("Each outcome's probability times n is drawn as a bar: a full column is 1. Bars below 1 go on the small "
           "list, the rest on the large list")
    while not small.empty() and not large.empty():
        lo = labels.index(small.pop())
        hi = labels.index(large.pop())
        own[lo] = scaled[lo]
        alias[lo] = hi
        top = scaled[lo] / total
        plane.path(labels[lo], bar(lo, 0.0, top), True, "done", True)
        plane.path(f"{labels[hi]} in column {labels[lo]}", bar(lo, top, 1.0), True, "path", True)
        own_point[lo] = plane.add(lo + 0.5, top / 2, labels[lo])
        alias_point[lo] = plane.add(lo + 0.5, (top + 1.0) / 2, labels[hi], "diamond")
        scaled[hi] = scaled[hi] + scaled[lo] - total  # what the large one gave away to fill the column
        plane.path(labels[hi], bar(hi, 0.0, scaled[hi] / total), True, "frontier" if scaled[hi] < total else "visited", True)
        if scaled[hi] < total:
            small.push(labels[hi])
        else:
            large.push(labels[hi])
    # Whatever is left is exactly full: the shares always add up to n columns.
    for stack in (large, small):
        while not stack.empty():
            i = labels.index(stack.pop())
            own[i] = total
            plane.path(labels[i], bar(i, 0.0, 1.0), True, "done", True)
            own_point[i] = plane.add(i + 0.5, 0.5, labels[i])
    return own, alias, own_point, alias_point


def sample(own: list[int], alias: list[int], total: int, prng: Prng) -> tuple[int, int]:
    """One draw: a column uniformly at random, then a coin that keeps the column's own outcome with probability
    own / total. Returns the outcome and the column."""
    column = prng.next_int(len(own))
    coin = prng.next_int(total)
    return (column if coin < own[column] else alias[column]), column


def linear_search(weights: list[int], prng: Prng) -> tuple[int, int]:
    """The plain way to draw: a point along the weights laid end to end, found by walking the running sum.
    Returns the outcome and the number of comparisons."""
    point = prng.next_int(sum(weights))
    running = 0
    for i, w in enumerate(weights):
        running += w
        if point < running:
            return i, i + 1
    return len(weights) - 1, len(weights)


def alias_method(labels: list[str], weights: list[int], samples: int, shown: int, prng: Prng, t: Tracer) -> list[int]:
    """Build the table, draw `samples` outcomes from it and return how often each came up."""
    n = len(weights)
    total = sum(weights)
    tallest = max(weights) * n / total
    plane = t.plane("columns", {"x_min": 0, "x_max": n, "y_min": 0, "y_max": 1.15 * max(1.0, tallest),
                                "x_label": "column", "y_label": "probability times n"})
    plane.path("full", [(0.0, 1.0), (float(n), 1.0)])
    own, alias, own_point, alias_point = build(plane, labels, weights, t)
    t.note(f"Every column is full and holds at most two outcomes. To sample: pick a column (1 in {n}), then keep its "
           "own outcome with probability equal to its own height, else take its alias")
    counts = [0] * n
    histogram = t.labelled_array("samples", counts, labels)
    for k in range(samples):
        if k == shown:
            t.note(f"Skipping ahead: {samples - shown} more samples, each one column and one coin")
            t.pause()
        outcome, column = sample(own, alias, total, prng)
        counts[outcome] += 1
        if k < shown:
            plane.probe(own_point[column] if outcome == column else alias_point[column])
            histogram.set(outcome, counts[outcome])
    t.resume()
    for i in range(n):
        histogram.set(i, counts[i])
    table = t.table("check", ["target", "drawn"], labels)
    for i in range(n):
        table.set(0, i, samples * weights[i] // total)
        table.set(1, i, counts[i])
    comparisons = 0
    for _ in range(samples):
        _, steps = linear_search(weights, prng)
        comparisons += steps
    t.set("linear search comparisons", comparisons)
    t.note(f"The target row is samples x probability, rounded down. Drawing the same number by walking the running "
           f"sum took {decimal(comparisons / samples)} comparisons per sample on average; the alias table takes one "
           "column and one coin, however many outcomes there are")
    return counts


def run(input: dict, t: Tracer) -> None:
    t.legend("frontier", "Below 1: small")
    t.legend("visited", "1 or more: large")
    t.legend("done", "Own share")
    t.legend("path", "Alias share")
    alias_method(input["labels"], input["weights"], input["samples"], input["shown"], Prng(input["seed"]), t)
