"""Bridges and articulation points: one depth-first search finds every edge and node the graph cannot lose."""

from algoviz import TracedGraph, Tracer

DISC, LOW = 0, 1  # the two rows of the table


class Search:
    """A depth-first search that numbers nodes as it discovers them and tracks how high each subtree can climb."""

    def __init__(self, g: TracedGraph, t: Tracer) -> None:
        self.g = g
        self.t = t
        self.times = t.table("times", ["disc", "low"], [g.label(u) for u in range(g.size())])
        self.disc = [0] * g.size()  # when each node was discovered, counting from 1; 0: not yet
        self.low = [0] * g.size()  # the earliest node its subtree reaches with at most one edge that leaves the tree
        self.clock = 0
        self.bridges: list[tuple[int, int]] = []
        self.is_cut = [False] * g.size()

    def set_low(self, u: int, time: int) -> None:
        self.low[u] = time
        self.times.set(LOW, u, time)
        self.g.set_value(u, time)

    def visit(self, u: int, parent: int) -> None:
        """Explore everything reachable from u that is not discovered yet. `parent` is -1 at a root."""
        g, t = self.g, self.t
        t.enter("visit", node=g.label(u))
        self.clock += 1
        self.disc[u] = self.clock
        self.times.set(DISC, u, self.clock)
        self.set_low(u, self.clock)
        g.mark_node(u, "active")
        children = 0
        for v in g.neighbors(u):
            if v == parent:
                continue  # the edge we came down
            if self.disc[v] == 0:
                children += 1
                if parent == -1 and children == 2:
                    self.found_root_cut(u)
                g.mark_edge(u, v, "tree")
                self.visit(v, u)
                if self.low[v] < self.low[u]:
                    self.set_low(u, self.low[v])  # whatever v's subtree reaches, u's subtree reaches too
                if self.low[v] > self.disc[u]:
                    self.found_bridge(u, v)
                if parent != -1 and self.low[v] >= self.disc[u] and not self.is_cut[u]:
                    self.found_cut(u, v)
            elif self.disc[v] < self.disc[u]:
                g.mark_edge(u, v, "rejected")  # an edge back up to an ancestor: it closes a cycle
                if self.disc[v] < self.low[u]:
                    self.set_low(u, self.disc[v])
        if not self.is_cut[u]:
            g.mark_node(u, "visited")
        t.exit()

    def found_bridge(self, u: int, v: int) -> None:
        g = self.g
        self.t.note(
            f"low[{g.label(v)}] = {self.low[v]} > disc[{g.label(u)}] = {self.disc[u]}: nothing under "
            f"{g.label(v)} reaches {g.label(u)} or higher, so {g.label(u)} – {g.label(v)} is a bridge"
        )
        self.bridges.append((u, v))
        g.mark_edge(u, v, "target")
        self.t.set("bridges", len(self.bridges))

    def found_cut(self, u: int, v: int) -> None:
        g = self.g
        self.t.note(
            f"low[{g.label(v)}] = {self.low[v]} ≥ disc[{g.label(u)}] = {self.disc[u]}: everything under "
            f"{g.label(v)} hangs on {g.label(u)}, so {g.label(u)} is a cut vertex"
        )
        self.mark_cut(u)

    def found_root_cut(self, u: int) -> None:
        g = self.g
        self.t.note(
            f"{g.label(u)} is where the search began and it has a second subtree: "
            f"only {g.label(u)} joins the two, so it is a cut vertex"
        )
        self.mark_cut(u)

    def mark_cut(self, u: int) -> None:
        self.is_cut[u] = True
        self.g.mark_node(u, "target")
        self.t.set("cut vertices", self.is_cut.count(True))


def bridges_and_articulation_points(g: TracedGraph, t: Tracer) -> tuple[list[tuple[int, int]], list[int]]:
    """Return the bridges, as (parent, child) pairs in the order they are proved, and the cut vertices."""
    search = Search(g, t)
    t.set("bridges", 0)
    t.set("cut vertices", 0)
    for start in range(g.size()):
        if search.disc[start] == 0:
            search.visit(start, -1)
    return search.bridges, [u for u in range(g.size()) if search.is_cut[u]]


def run(input: dict, t: Tracer) -> None:
    bridges_and_articulation_points(t.graph("g", input["graph"]), t)
