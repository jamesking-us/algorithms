"""Hamiltonian path by backtracking: extend a path to an unvisited neighbour, and step back from every dead end."""

from algoviz import TracedGraph, TracedStack, Tracer


class Search:
    """The path built so far, kept on a stack, and which nodes it already visits."""

    def __init__(self, g: TracedGraph, t: Tracer, cycle: bool) -> None:
        self.g = g
        self.cycle = cycle  # whether the path must also close up into a cycle
        self.stack: TracedStack = t.stack("path", of="g")
        self.path: list[int] = []
        self.on_path = [False] * g.size()

    def extend(self, u: int) -> bool:
        """Add u to the path and try to finish it from there. If that fails, take u off again and return False."""
        if self.path:
            self.g.mark_edge(self.path[-1], u, "path")
        self.path.append(u)
        self.on_path[u] = True
        self.stack.push(u)
        self.g.mark_node(u, "pivot" if len(self.path) == 1 else "path")

        if len(self.path) == self.g.size():
            if not self.cycle:
                return True
            for v in self.g.neighbors(u):
                if v == self.path[0]:
                    self.g.mark_edge(u, v, "path")  # the edge back to the start closes the cycle
                    return True
        else:
            for v in self.g.neighbors(u):
                if not self.on_path[v] and self.extend(v):
                    return True

        # A dead end: no way on from u reaches every node. Step back.
        self.stack.pop()
        self.on_path[u] = False
        self.path.pop()
        self.g.mark_node(u, "idle")
        if self.path:
            self.g.mark_edge(self.path[-1], u, "idle")
        return False


def hamiltonian_path(g: TracedGraph, t: Tracer, cycle: bool) -> list[int]:
    """Return the nodes of a path that visits every node once (closing into a cycle if `cycle`), or [] if there is none."""
    search = Search(g, t, cycle)
    # A cycle passes through every node, so it may as well start at the first; a path may start anywhere.
    starts = 1 if cycle else g.size()
    for start in range(starts):
        if search.extend(start):
            for u in search.path:
                g.mark_node(u, "done")
            t.set("length", len(search.path))
            return search.path
    t.note(f"Every start has been tried: there is no Hamiltonian {'cycle' if cycle else 'path'}")
    return []


def run(input: dict, t: Tracer) -> None:
    hamiltonian_path(t.graph("g", input["graph"]), t, input["cycle"])
