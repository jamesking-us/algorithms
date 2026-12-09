"""Yen's algorithm: the k cheapest loopless paths from a source to a target, each new one a detour from one found before."""

from algoviz import TracedGraph, Tracer

INFINITY = float("inf")


def cheapest_path(g: TracedGraph, source: int, target: int, removed_node: list[bool], removed_edge: list[list[bool]]) -> list[int]:
    """Dijkstra's algorithm on what is left of the graph: the cheapest path from source to target, or [] if none.

    The next node to settle is the unsettled one with the smallest distance, the lower number on a tie.
    """
    n = g.size()
    dist = [INFINITY] * n
    parent = [-1] * n
    done = [False] * n
    dist[source] = 0
    while True:
        u = -1
        for v in range(n):
            if not done[v] and not removed_node[v] and dist[v] < INFINITY and (u == -1 or dist[v] < dist[u]):
                u = v
        if u == -1 or u == target:
            break
        done[u] = True
        for v in g.neighbors(u):
            if removed_node[v] or removed_edge[u][v]:
                continue
            candidate = dist[u] + g.weight(u, v)
            if candidate < dist[v]:
                dist[v] = candidate
                parent[v] = u
    if dist[target] == INFINITY:
        return []
    path = [target]
    while path[-1] != source:
        path.append(parent[path[-1]])
    path.reverse()
    return path


def path_cost(g: TracedGraph, path: list[int]) -> int:
    total = 0
    for i in range(len(path) - 1):
        total += g.weight(path[i], path[i + 1])
    return int(total)


def describe(g: TracedGraph, path: list[int]) -> str:
    """The path as its node labels, e.g. "C-E-F-H (cost 5)"."""
    return "-".join(g.label(v) for v in path) + f" (cost {path_cost(g, path)})"


class Yen:
    def __init__(self, g: TracedGraph, t: Tracer) -> None:
        self.g = g
        self.t = t
        self.found: list[list[int]] = []  # the paths found so far, cheapest first
        self.candidates: list[list[int]] = []  # every candidate ever offered, in order: its number is its place here
        self.queue = t.priority_queue("candidates")
        self.in_found = [[False] * g.size() for _ in range(g.size())]  # edges on a path found so far

    def accept(self, path: list[int]) -> None:
        self.found.append(path)
        for i in range(len(path) - 1):
            self.in_found[path[i]][path[i + 1]] = True
            if not self.g.directed:
                self.in_found[path[i + 1]][path[i]] = True
            self.g.mark_edge(path[i], path[i + 1], "path")
        self.t.set(f"path {len(self.found)}", describe(self.g, path))

    def restore(self, u: int, v: int) -> None:
        """Put an edge back as it was: part of a path found, or plain."""
        self.g.mark_edge(u, v, "path" if self.in_found[u][v] else "idle")

    def spur(self, previous: list[int], i: int, target: int) -> None:
        """Leave the previous path at its node i, and find the cheapest way to the target that is not a path found already."""
        g = self.g
        n = g.size()
        root = previous[: i + 1]
        spur_node = previous[i]
        removed_node = [False] * n
        removed_edge = [[False] * n for _ in range(n)]
        # The root path may not be crossed again, and no found path that shares the root may be followed onwards.
        for v in root[:-1]:
            removed_node[v] = True
        for path in self.found:
            if len(path) > i + 1 and path[: i + 1] == root:
                removed_edge[path[i]][path[i + 1]] = True

        g.mark_node(spur_node, "pivot")
        for k in range(i):
            g.mark_node(root[k], "rejected")
            g.mark_edge(root[k], root[k + 1], "tree")
        removed = [(u, v) for u in range(n) for v in range(n) if removed_edge[u][v]]
        for u, v in removed:
            g.mark_edge(u, v, "rejected")

        detour = cheapest_path(g, spur_node, target, removed_node, removed_edge)
        if detour:
            for k in range(len(detour) - 1):
                g.mark_edge(detour[k], detour[k + 1], "frontier")
            whole = root[:-1] + detour
            if whole in self.candidates:
                self.t.note(f"Spur from {g.label(spur_node)} gives {describe(g, whole)} again: it is already a candidate")
            else:
                self.candidates.append(whole)
                self.queue.push(len(self.candidates), path_cost(g, whole))
                self.t.note(f"Spur from {g.label(spur_node)}: candidate {len(self.candidates)} is {describe(g, whole)}")
            for k in range(len(detour) - 1):
                self.restore(detour[k], detour[k + 1])
        else:
            self.t.note(f"Spur from {g.label(spur_node)}: with those edges removed the target cannot be reached")

        for u, v in removed:
            self.restore(u, v)
        for k in range(i):
            g.mark_node(root[k], "idle")
            self.restore(root[k], root[k + 1])
        g.mark_node(spur_node, "idle")


def yen(g: TracedGraph, t: Tracer, source: int, target: int, k: int) -> list[list[int]]:
    """Return up to k loopless paths from source to target, cheapest first."""
    search = Yen(g, t)
    g.mark_node(target, "target")
    nothing_removed = [False] * g.size()
    no_edge_removed = [[False] * g.size() for _ in range(g.size())]
    first = cheapest_path(g, source, target, nothing_removed, no_edge_removed)
    if not first:
        t.note("The target cannot be reached at all")
        return []
    search.accept(first)
    while len(search.found) < k:
        previous = search.found[-1]
        for i in range(len(previous) - 1):
            search.spur(previous, i, target)
        if search.queue.empty():
            t.note(f"No candidates are left: there are only {len(search.found)} loopless paths")
            break
        best = search.queue.pop()
        search.accept(search.candidates[best - 1])
    return search.found


def run(input: dict, t: Tracer) -> None:
    t.legend("pivot", "Spur node")
    t.legend("tree", "Root path")
    t.legend("rejected", "Removed")
    t.legend("frontier", "Detour")
    t.legend("path", "Path found")
    g = t.graph("g", input["graph"])
    yen(g, t, input["source"], input["target"], input["k"])
