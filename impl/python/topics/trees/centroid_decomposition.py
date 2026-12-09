"""Centroid decomposition: remove a node that splits the tree into pieces of at most half its size, and repeat in every piece."""

from algoviz import TracedGraph, TracedNode, Tracer

NONE = -1


class CentroidDecomposition:
    """Builds the centroid tree of a tree.

    A centroid of a tree of `total` nodes is a node whose removal leaves no piece of more than
    total / 2 nodes; every tree has one. Removing it and recursing into each piece gives the
    centroid tree: its root is the first centroid and the children of a centroid are the
    centroids of the pieces it left. Every piece is at most half the size of the one before,
    so the centroid tree is at most log2(n) + 1 levels deep.
    """

    def __init__(self, t: Tracer, tree: TracedGraph) -> None:
        self.t = t
        self.tree = tree
        self.n = tree.size()
        self.removed = [False] * self.n
        self.size = [0] * self.n
        self.centroids = t.nodes("centroid tree", "tree")
        self.order: list[int] = []  # the centroids in the order they are found
        t.legend("done", "Removed centroid")
        t.legend("rejected", "Cut")

    def decompose(self, entry: int) -> TracedNode:
        """The centroid tree of the piece that contains `entry`."""
        return self._decompose(entry, None, "")

    def _decompose(self, entry: int, above: TracedNode | None, field: str) -> TracedNode:
        total = self._sizes(entry, NONE)
        if total > 1:
            self.t.note(f"A piece of {total} nodes: from {self.tree.label(entry)}, step towards any part of more than {total // 2}")
        centroid = self._find(entry, total)
        self.removed[centroid] = True
        self.order.append(centroid)
        self.tree.mark_node(centroid, "done")
        node = self.centroids.create(centroid, self.tree.label(centroid))
        if above is not None:
            above.set_child(field, node)
        pieces = []
        for v in self.tree.neighbors(centroid):
            if not self.removed[v]:
                pieces.append(v)
        for v in pieces:
            self.tree.mark_edge(centroid, v, "rejected")  # removing the centroid cuts its edges
        if pieces:
            self.t.note(f"Remove {self.tree.label(centroid)}: {len(pieces)} piece{'s' if len(pieces) > 1 else ''} left, "
                        f"none bigger than {total // 2}")
        for k, v in enumerate(pieces):
            self._decompose(v, node, str(k))
        return node

    def _sizes(self, u: int, parent: int) -> int:
        """The size of u's subtree within its piece, with the piece hung from the node the search began at."""
        self.size[u] = 1
        for v in self.tree.neighbors(u):
            if v != parent and not self.removed[v]:
                self.size[u] += self._sizes(v, u)
        self.tree.set_value(u, self.size[u])
        return self.size[u]

    def _find(self, entry: int, total: int) -> int:
        """Walk from the entry towards a part of more than total / 2 nodes until there is none."""
        u = entry
        came_from = NONE
        walked = [u]
        self.tree.mark_node(u, "active")
        while True:
            heavier = NONE
            for v in self.tree.neighbors(u):
                if heavier == NONE and v != came_from and not self.removed[v] and 2 * self.size[v] > total:
                    heavier = v
            if heavier == NONE:
                break  # every part below u is at most half, and so is the part above: total - size[u] < total / 2
            came_from = u
            u = heavier
            walked.append(u)
            self.tree.mark_node(u, "active")
        for v in walked[:-1]:
            self.tree.mark_node(v, "idle")
        return u


def run(input: dict, t: Tracer) -> None:
    tree = t.graph("tree", input["tree"])
    decomposition = CentroidDecomposition(t, tree)
    decomposition.decompose(input["start"])
