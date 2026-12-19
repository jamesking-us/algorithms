"""Streaming quantiles with a KLL-style sketch: compactors of k items stacked in levels. Level h
holds items that each stand for 2^h items of the stream. When a level is full it is sorted, every
other item is kept, from a random first position, and the kept items move up a level with double
the weight. The median or the 99th percentile is then read off the weighted items in order.

Every compaction at level h moves any rank by at most 2^h, so the sum of those weights is a
bound on the rank error that holds for every stream; the random offsets make most errors cancel.
"""

from algoviz import Prng, TracedPlane, TracedPlot, Tracer


class Sketch:
    """Levels of at most k items; an item at level h weighs 2^h. k is even."""

    def __init__(self, k: int, plane: TracedPlane, prng: Prng, random_offsets: bool, t: Tracer) -> None:
        self.k = k
        self.plane = plane
        self.prng = prng
        self.random_offsets = random_offsets
        self.t = t
        self.levels: list[list[tuple[int, int]]] = [[]]  # each item: (value, point on the plane)
        self.bound = 0  # the most any rank can be off by: the weight of every compaction so far

    def size(self) -> int:
        return sum(len(level) for level in self.levels)

    def insert(self, value: int) -> None:
        self.levels[0].append((value, self.plane.add(value, 0.0)))
        h = 0
        while len(self.levels[h]) >= self.k:
            self.compact(h)
            h += 1

    def compact(self, h: int) -> None:
        """Sort a full level, keep every other item from a random start and move those up a level."""
        items = sorted(self.levels[h])  # by value, ties by point: the same order in every language
        offset = self.prng.next_int(2) if self.random_offsets else 0
        kept = [items[i] for i in range(offset, len(items), 2)]
        dropped = [items[i][1] for i in range(1 - offset, len(items), 2)]
        self.t.set("compaction", f"level {h}: keep positions {offset}, {offset + 2}, {offset + 4}, ...")
        self.plane.mark_all(dropped, "rejected")
        self.plane.remove_all(dropped)
        if h + 1 == len(self.levels):
            self.levels.append([])
        for value, point in kept:
            self.plane.move(point, value, h + 1.0)
        self.levels[h] = []
        self.levels[h + 1] += kept
        self.bound += 1 << h
        self.t.set("rank error bound", self.bound)

    def weighted(self) -> list[tuple[int, int, int]]:
        """Every stored item as (value, weight, point), in order of value; ties by level, then point."""
        items = []
        for h in range(len(self.levels)):
            for value, point in self.levels[h]:
                items.append((value, h, point))
        items.sort()
        return [(value, 1 << h, point) for value, h, point in items]

    def rank(self, value: int) -> int:
        """The estimated number of stream items at or below the value."""
        return sum(weight for v, weight, _ in self.weighted() if v <= value)

    def quantile(self, percent: int, n: int) -> tuple[int, int]:
        """The first stored item whose weighted rank reaches percent% of n, and its point."""
        total = 0
        for value, weight, point in self.weighted():
            total += weight
            if total * 100 >= percent * n:
                return value, point
        raise ValueError("the weights add up to less than n")


def top_level(k: int, n: int) -> int:
    """The highest level n items can reach: level h appears once k items of weight 2^(h-1) have been seen."""
    h = 0
    while k * (1 << h) <= n:
        h += 1
    return h


def run(input: dict, t: Tracer) -> None:
    k = input["k"]
    stream = input["stream"]
    n = len(stream)
    t.legend("rejected", "Discarded")
    t.legend("path", "Sketch answer")
    t.legend("target", "Exact answer")
    levels = top_level(k, n)
    plane = t.plane("sketch", {"x_min": 0, "x_max": 1000, "y_min": -0.5, "y_max": levels + 0.5,
                               "x_label": "value", "y_label": "level"})
    memory = t.plot("memory", ["stream", "sketch"], "items seen", "items stored", steps=["sketch"])
    sketch = Sketch(k, plane, Prng(input["seed"]), input["random_offsets"], t)
    seen: list[int] = []  # the whole stream, which the sketch exists to avoid keeping: for comparison only
    for value in stream:
        sketch.insert(value)
        seen.append(value)
        memory.add("stream", len(seen), len(seen))
        memory.add("sketch", len(seen), sketch.size())

    ordered = sorted(seen)
    for percent in input["queries"]:
        value, point = sketch.quantile(percent, n)
        exact = ordered[(percent * n + 99) // 100 - 1]
        plane.path("sketch answer", [(value, -0.5), (value, levels + 0.5)], state="path")
        plane.path("exact answer", [(exact, -0.5), (exact, levels + 0.5)], state="target")
        plane.probe(point)
        estimated = sketch.rank(value)
        true_rank = sum(1 for v in seen if v <= value)
        t.note(f"p{percent}: the sketch says {value}, exactly it is {exact}. Rank of {value}: "
               f"{estimated} in the sketch, {true_rank} in the stream, off by {abs(estimated - true_rank)} "
               f"(bound {sketch.bound})")
    t.note(f"{n} items seen, {sketch.size()} stored")
