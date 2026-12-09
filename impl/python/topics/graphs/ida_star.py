"""IDA*: depth-first searches that give up beyond a bound on cost so far plus estimated cost to go, raising the bound each time."""

from algoviz import TracedGraph, TracedGrid, Tracer


class BoundedSearch:
    """Depth-first searches from one source, each cut off where cost so far plus estimate exceeds a bound."""

    def __init__(self, g: TracedGraph, t: Tracer, estimate: TracedGrid, goal: int) -> None:
        self.g = g
        self.t = t
        self.estimate = estimate  # one row: the estimated cost from each node to the goal
        self.goal = goal
        self.on_path = [False] * g.size()
        self.touched: list[int] = []  # the nodes shown in this round
        self.path: list[int] = []  # filled in backwards once the goal is found
        self.next_bound: int | None = None  # the smallest f that went over the bound in this round
        self.expanded = 0
        self.cost = 0  # what the route found costs

    def search(self, u: int, cost: int, bound: int) -> bool:
        """Depth-first search from u, reached at this cost, that never revisits its own path. Returns whether it reached the goal."""
        h = self.estimate.get(0, u)
        f = cost + h
        self.g.set_value(u, f)
        if u not in self.touched:
            self.touched.append(u)
        if f > bound:
            self.g.mark_node(u, "rejected")  # over the bound: this round goes no further here
            if self.next_bound is None or f < self.next_bound:
                self.next_bound = f
                self.t.set("next bound", f)
            return False
        if u == self.goal:
            self.path.append(u)
            self.cost = cost
            return True

        self.g.mark_node(u, "active")
        self.on_path[u] = True
        self.expanded += 1
        for v in self.g.neighbors(u):
            if not self.on_path[v]:
                self.g.mark_edge(u, v, "tree")
                if self.search(v, cost + int(self.g.weight(u, v)), bound):
                    self.path.append(u)
                    return True
                self.g.mark_edge(u, v, "idle")
        self.on_path[u] = False
        self.g.mark_node(u, "visited")
        return False

    def clear(self) -> None:
        """Wipe this round's numbers and marks before the next round starts again from the source."""
        for u in self.touched:
            self.g.set_value(u, None)
            self.g.mark_node(u, "target" if u == self.goal else "idle")
        self.touched = []


def ida_star(
    g: TracedGraph, t: Tracer, estimate: TracedGrid, source: int, goal: int
) -> tuple[list[int], int, int]:
    """Return the nodes of a cheapest path from source to goal ([] if there is none),
    the number of rounds, and the number of node expansions over all rounds."""
    search = BoundedSearch(g, t, estimate, goal)
    g.mark_node(goal, "target")
    bound = estimate.get(0, source)
    rounds = 0
    while True:
        rounds += 1
        t.set("round", rounds)
        t.set("bound", bound)
        search.next_bound = None
        t.set("next bound", None)
        found = search.search(source, 0, bound)
        t.set("expanded", search.expanded)
        if found:
            path = search.path[::-1]
            for k, u in enumerate(path):
                g.mark_node(u, "path")
                if k > 0:
                    g.mark_edge(path[k - 1], u, "path")
            t.set("route cost", search.cost)
            return path, rounds, search.expanded
        if search.next_bound is None:
            t.note(
                "Nothing went over the bound, so every route has been tried: there is no route to the goal"
            )
            return [], rounds, search.expanded
        search.clear()
        bound = search.next_bound


def run(input: dict, t: Tracer) -> None:
    g = t.graph("g", input["graph"])
    estimate = t.grid("estimate", input["estimate"])
    ida_star(g, t, estimate, input["source"], input["goal"])
