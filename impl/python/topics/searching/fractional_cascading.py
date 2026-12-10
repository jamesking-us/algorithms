"""Fractional cascading: search several sorted lists for the same value with one binary search, then a
constant amount of work per list, by copying every second value of each list into the list above."""

from algoviz import TracedGraph, TracedGrid, Tracer


class Level:
    """One augmented list: the native values of its own list merged with every second value of the level below.

    values[p] is the value at position p; native[p] says whether it came from this level's own list.
    first_native[p] is the index, in the level's own list, of the first native value at or after position p.
    bridge[p] is the position in the level below of the first promoted copy at or after p (or the end).
    Both have one more entry than values, for a search that runs off the end."""

    def __init__(self, own: list[int], below: "Level | None") -> None:
        self.values: list[int] = []
        self.native: list[bool] = []
        self.source: list[int] = []  # where a promoted copy came from in the level below; -1 for natives
        promoted = [] if below is None else list(range(1, len(below.values), 2))
        i, j = 0, 0
        while i < len(own) or j < len(promoted):
            if j == len(promoted) or (i < len(own) and own[i] <= below.values[promoted[j]]):
                self.values.append(own[i])
                self.native.append(True)
                self.source.append(-1)
                i += 1
            else:
                self.values.append(below.values[promoted[j]])
                self.native.append(False)
                self.source.append(promoted[j])
                j += 1
        below_size = 0 if below is None else len(below.values)
        self.first_native = []
        self.bridge = []
        natives, copies = 0, 0
        for p in range(len(self.values) + 1):
            self.first_native.append(natives)
            self.bridge.append(min(2 * copies + 1, below_size))
            if p < len(self.values):
                if self.native[p]:
                    natives += 1
                else:
                    copies += 1
        self.natives = natives


def build(lists: list[list[int]]) -> list[Level]:
    """The augmented lists, from the bottom up: the last list as it is, each one above merged with every
    second value of the one below."""
    levels: list[Level] = []
    below = None
    for own in reversed(lists):
        below = Level(own, below)
        levels.append(below)
    levels.reverse()
    return levels


def search_all(levels: list[Level], g: TracedGraph, first: list[int], answers: TracedGrid, t: Tracer,
               query: int, x: int) -> list[int]:
    """For each list, the index of its first value >= x (its length if there is none)."""
    t.set("x", x)
    found = []
    nodes: list[list[int]] = []  # [level, position] of every node whose mark changed, to put back afterwards
    bridges: list[list[int]] = []  # [level, position] of every bridge followed
    # One binary search, in the top augmented list only.
    top = levels[0]
    lo, hi = 0, len(top.values)
    while lo < hi:
        mid = lo + (hi - lo) // 2
        g.mark_node(first[0] + mid, "active")
        if top.values[mid] < x:
            lo = mid + 1
        else:
            hi = mid
        g.mark_node(first[0] + mid, base(top, mid))
    p = lo
    for k, level in enumerate(levels):
        if k > 0:
            # Follow the bridge down: the first value >= x in this level is at d or just before it.
            above = levels[k - 1]
            d = above.bridge[p]
            if d < len(level.values):
                copy = bridge_from(above, p)
                g.mark_edge(first[k - 1] + copy, first[k] + d, "path")
                bridges.append([k - 1, copy])
            p = d
            if d > 0:
                g.mark_node(first[k] + d - 1, "active")
                if level.values[d - 1] >= x:
                    p = d - 1  # its mark changes again just below
                else:
                    g.mark_node(first[k] + d - 1, base(level, d - 1))
        answer = level.first_native[p]
        found.append(answer)
        at = native_position(level, answer)
        if p < len(level.values) and p != at:
            g.mark_node(first[k] + p, "pivot")
            nodes.append([k, p])
        if answer < level.natives:
            g.mark_node(first[k] + at, "path")
            nodes.append([k, at])
            answers.set(k, query, level.values[at])
        else:
            answers.set_text(k, query, "none")
    # Put the picture back for the next query.
    for k, q in bridges:
        g.mark_edge(first[k] + q, first[k + 1] + levels[k].source[q], "tree")
    for k, q in nodes:
        g.mark_node(first[k] + q, base(levels[k], q))
    return found


def base(level: Level, p: int) -> str:
    """The mark a node has between queries: promoted copies stand out, native values do not."""
    return "idle" if level.native[p] else "frontier"


def bridge_from(level: Level, p: int) -> int:
    """The position of the first promoted copy at or after p."""
    while level.native[p]:
        p += 1
    return p


def native_position(level: Level, index: int) -> int:
    """The position in the augmented list of the native value with this index in the level's own list."""
    for p in range(len(level.values)):
        if level.native[p]:
            if index == 0:
                return p
            index -= 1
    return len(level.values)


def graph_spec(levels: list[Level]) -> dict:
    """Each augmented list as a row of nodes, top to bottom, joined left to right; each promoted copy joined
    by a bridge to the value it copies in the row below."""
    widest = max(len(level.values) for level in levels)
    nodes, edges = [], []
    first = 0
    for k, level in enumerate(levels):
        size = len(level.values)
        for p in range(size):
            x = (p + 0.5 + (widest - size) / 2) / widest
            y = 0.1 + 0.8 * k / max(1, len(levels) - 1)
            nodes.append({"label": str(level.values[p]), "x": x, "y": y})
            if p > 0:
                edges.append([first + p - 1, first + p, 1])
        if k > 0:
            above_first = first - len(levels[k - 1].values)
            for q, source in enumerate(levels[k - 1].source):
                if source >= 0:
                    edges.append([above_first + q, first + source, 1])
        first += size
    return {"directed": False, "nodes": nodes, "edges": edges}


def fractional_cascading(lists: list[list[int]], queries: list[int], t: Tracer) -> list[list[int]]:
    """For each query x, the index in each list of its first value >= x."""
    levels = build(lists)
    t.legend("frontier", "Promoted copy")
    t.legend("tree", "Bridge")
    t.legend("pivot", "First value >= x")
    t.legend("path", "Answer")
    g = t.graph("lists", graph_spec(levels))
    first = []
    total = 0
    for level in levels:
        first.append(total)
        total += len(level.values)
    answers = t.table("answers", [f"list {k + 1}" for k in range(len(lists))], [f"x = {x}" for x in queries])
    # Show how the structure was built, bottom up.
    t.note(f"Row {len(levels)} is list {len(levels)} as it is; each row above adds copies of every second value below it")
    for k in range(len(levels) - 2, -1, -1):
        t.note(f"Row {k + 1}: list {k + 1} merged with every second value of row {k + 2}")
        for q, source in enumerate(levels[k].source):
            if source >= 0:
                g.mark_node(first[k] + q, "frontier")
                g.mark_edge(first[k] + q, first[k + 1] + source, "tree")
    results = []
    for query, x in enumerate(queries):
        t.note(f"Find the first value >= {x} in every list: binary search the top row, then follow bridges down")
        results.append(search_all(levels, g, first, answers, t, query, x))
    return results


def run(input: dict, t: Tracer) -> None:
    fractional_cascading(input["lists"], input["queries"], t)
