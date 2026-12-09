"""Iterative deepening depth-first search: depth-limited searches with limits 0, 1, 2, ... until one finds the target."""

from algoviz import TracedGraph, Tracer


class Deepening:
    """Depth-limited searches from one source. Each remembers only the path it is on."""

    def __init__(self, g: TracedGraph, t: Tracer, target: int) -> None:
        self.g = g
        self.t = t
        self.target = target
        # Untraced adjacency, to tell whether there is anything past a node.
        self.beyond: list[list[int]] = [[] for _ in range(g.size())]
        for u, v, _ in g.edges():
            self.beyond[u].append(v)
            if not g.directed:
                self.beyond[v].append(u)
        self.on_path = [False] * g.size()
        self.visits = [0] * g.size()  # how often each node has been visited, over all rounds
        self.total = 0
        self.touched: list[int] = []  # the nodes marked in this round
        self.path: list[int] = []  # filled in backwards once the target is found
        self.cut_off = False

    def search(self, u: int, budget: int) -> bool:
        """Depth-first search from u that goes at most `budget` more edges and never revisits its own path.

        Returns whether it reached the target. Sets cut_off if it stopped at a node with more beyond it.
        """
        self.t.enter("search", node=self.g.label(u), budget=budget)
        self.visits[u] += 1
        self.total += 1
        self.g.set_value(u, self.visits[u])
        if u == self.target:
            self.path.append(u)
            self.t.exit()
            return True
        self.touched.append(u)
        if budget == 0:
            if any(not self.on_path[v] for v in self.beyond[u]):
                self.cut_off = True  # the limit stopped us here: a deeper round may find more
                self.g.mark_node(u, "frontier")
            else:
                self.g.mark_node(u, "visited")
            self.t.exit()
            return False

        self.g.mark_node(u, "active")
        self.on_path[u] = True
        for v in self.g.neighbors(u):
            if not self.on_path[v]:
                self.g.mark_edge(u, v, "tree")
                if self.search(v, budget - 1):
                    self.path.append(u)
                    self.t.exit()
                    return True
                self.g.mark_edge(u, v, "idle")
        self.on_path[u] = False
        self.g.mark_node(u, "visited")
        self.t.exit()
        return False

    def clear(self) -> None:
        """Forget this round's marks before the next round starts again from the source."""
        for u in self.touched:
            self.g.mark_node(u, "idle")
        self.touched = []


def iterative_deepening(g: TracedGraph, t: Tracer, source: int, target: int) -> tuple[list[int], int]:
    """Return a fewest-edges path from source to target ([] if there is none) and the number of nodes visited."""
    search = Deepening(g, t, target)
    g.mark_node(target, "target")
    limit = 0
    while True:
        t.set("limit", limit)
        before = search.total
        search.cut_off = False
        found = search.search(source, limit)
        t.set("visited this round", search.total - before)
        t.set("visited in all", search.total)
        if found:
            path = search.path[::-1]
            for k, u in enumerate(path):
                g.mark_node(u, "path")
                if k > 0:
                    g.mark_edge(path[k - 1], u, "path")
            return path, search.total
        if not search.cut_off:
            t.note(
                "Nothing was cut off by the limit, so every reachable node has been seen: there is no route"
            )
            return [], search.total
        search.clear()
        limit += 1


def run(input: dict, t: Tracer) -> None:
    iterative_deepening(t.graph("g", input["graph"]), t, input["source"], input["target"])
