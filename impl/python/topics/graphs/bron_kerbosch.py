"""Bron-Kerbosch with pivoting: list every maximal clique of an undirected graph."""

from algoviz import TracedGraph, TracedText, Tracer


class CliqueFinder:
    """The recursive search. Sets of nodes are lists in increasing node order."""

    def __init__(self, g: TracedGraph, t: Tracer, found: TracedText) -> None:
        self.g = g
        self.t = t
        self.found = found
        n = g.size()
        self.adjacent = [[False] * n for _ in range(n)]
        for u, v, _ in g.edges():
            self.adjacent[u][v] = True
            self.adjacent[v][u] = True
        self.shown = ["idle"] * n  # the mark each node has on screen
        self.cliques: list[list[int]] = []

    def show(self, r: list[int], p: list[int], x: list[int], pivot: int) -> None:
        """Colour the nodes of R, P and X and the pivot, changing only the marks that differ."""
        for v in range(self.g.size()):
            if v == pivot:
                state = "pivot"
            elif v in r:
                state = "path"
            elif v in p:
                state = "frontier"
            elif v in x:
                state = "rejected"
            else:
                state = "idle"
            if self.shown[v] != state:
                self.shown[v] = state
                self.g.mark_node(v, state)

    def names(self, nodes: list[int]) -> str:
        return "{" + ", ".join(self.g.label(v) for v in nodes) + "}"

    def choose_pivot(self, p: list[int], x: list[int]) -> int:
        """The node of P or X with the most neighbours in P (the first in node order on a tie)."""
        pivot = -1
        most = -1
        for u in sorted(p + x):
            count = 0
            for v in p:
                if self.adjacent[u][v]:
                    count += 1
            if count > most:
                pivot = u
                most = count
        return pivot

    def expand(self, r: list[int], p: list[int], x: list[int]) -> None:
        """Report every maximal clique that contains all of R, some of P and none of X.

        R is a clique; P holds the nodes that could extend it and X those that could too but whose
        cliques have all been reported already.
        """
        self.t.enter("expand", R=self.names(r), P=self.names(p), X=self.names(x))
        if not p and not x:
            self.show(r, p, x, -1)
            self.cliques.append(list(r))
            for v in r:
                self.g.mark_node(v, "done")
                self.shown[v] = "done"
            self.found.append("{" + ",".join(self.g.label(v) for v in r) + "} ")
        elif not p:
            self.show(r, p, x, -1)  # everything that could extend R is in X: these cliques were reported already
        else:
            pivot = self.choose_pivot(p, x)
            self.show(r, p, x, pivot)
            # Every maximal clique contains the pivot or one of its non-neighbours, so branching on those is enough.
            for v in [v for v in p if not self.adjacent[pivot][v]]:
                self.expand(sorted(r + [v]), [w for w in p if self.adjacent[v][w]], [w for w in x if self.adjacent[v][w]])
                p = [w for w in p if w != v]
                x = sorted(x + [v])
                self.show(r, p, x, pivot)
        self.t.exit()

def maximal_cliques(g: TracedGraph, t: Tracer) -> list[list[int]]:
    """Return every maximal clique, each as a list of nodes in increasing order, in the order they are found."""
    finder = CliqueFinder(g, t, t.text("cliques", ""))
    finder.expand([], list(range(g.size())), [])
    return finder.cliques


def run(input: dict, t: Tracer) -> None:
    t.legend("path", "In R (the clique)")
    t.legend("frontier", "In P (candidates)")
    t.legend("rejected", "In X (excluded)")
    t.legend("done", "Maximal clique")
    maximal_cliques(t.graph("g", input["graph"]), t)
