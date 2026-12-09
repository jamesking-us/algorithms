"""Lowest common ancestor by binary lifting: a table of every node's 1st, 2nd, 4th, 8th... ancestor lets two nodes climb to where their paths meet in O(log n) jumps."""

from algoviz import TracedGraph, Tracer


class BinaryLifting:
    """Answers lowest-common-ancestor queries on a rooted tree.

    up[k][v] is the ancestor 2^k levels above v. The root counts as its own parent, so a
    jump past the top stops at the root. Each row follows from the row above:
    up[k][v] = up[k - 1][up[k - 1][v]], two jumps of half the length.
    """

    def __init__(self, t: Tracer, tree: TracedGraph, root: int) -> None:
        self.t = t
        self.tree = tree
        self.n = tree.size()
        self.levels = 1
        while (1 << self.levels) < self.n:
            self.levels += 1  # jumps of 1, 2, ..., 2^(levels - 1) add up to at least n - 1, the deepest depth
        rows = [f"{1 << k} up" for k in range(self.levels)]
        self.up = t.table("up", rows, [tree.label(v) for v in range(self.n)])
        self.depth = [0] * self.n
        self.marked: list[int] = []  # nodes the last query marked
        self._parents(root)
        self._fill()

    def _parents(self, root: int) -> None:
        """Breadth-first from the root: every node's depth (beside it) and parent (row 1 up)."""
        self.t.note("Breadth-first from the root: the depth of each node, and its parent in row 1 up")
        queue = self.t.queue("queue", of="tree")
        seen = [False] * self.n
        seen[root] = True
        self.tree.set_value(root, 0)
        self.up.set(0, root, root)  # the root is its own parent
        queue.push(root)
        while not queue.empty():
            u = queue.pop()
            for v in self.tree.neighbors(u):
                if not seen[v]:
                    seen[v] = True
                    self.depth[v] = self.depth[u] + 1
                    self.tree.set_value(v, self.depth[v])
                    self.up.set(0, v, u)
                    queue.push(v)

    def _fill(self) -> None:
        """Row k from row k - 1: going up 2^k is going up 2^(k-1) twice."""
        for k in range(1, self.levels):
            self.t.note(f"Row {1 << k} up: {1 << (k - 1)} up, then {1 << (k - 1)} up again from there")
            for v in range(self.n):
                halfway = self.up.get(k - 1, v)
                above = self.up.get(k - 1, halfway)
                self.up.set(k, v, above)

    def lca(self, a: int, b: int) -> int:
        """The deepest node that is an ancestor of both a and b (a node counts as its own ancestor)."""
        for node in self.marked:
            self.tree.mark_node(node, "idle")
        self.marked = []
        self.t.note(f"Lowest common ancestor of {self.tree.label(a)} and {self.tree.label(b)}")
        self._mark(a, "active")
        self._mark(b, "active")
        if self.depth[a] < self.depth[b]:
            a, b = b, a  # let a be the deeper one
        diff = self.depth[a] - self.depth[b]
        if diff > 0:
            self.t.note(f"{self.tree.label(a)} is {diff} levels deeper: lift it by the powers of two that add up to {diff}")
        for k in range(self.levels):
            if (diff >> k) & 1:
                above = self.up.get(k, a)
                self._climb(a, above)
                a = above
        if a == b:
            self.t.note("They meet: one node was an ancestor of the other")
        else:
            self.t.note("Same depth, different nodes: lift both by each power of two, largest first, unless they would meet")
            for k in range(self.levels - 1, -1, -1):
                above_a = self.up.get(k, a)
                above_b = self.up.get(k, b)
                if above_a != above_b:  # still below the meeting point: take the jump
                    self._climb(a, above_a)
                    self._climb(b, above_b)
                    a = above_a
                    b = above_b
            parent = self.up.get(0, a)  # a and b are now children of the answer
            self._mark(a, "visited")
            self._mark(b, "visited")
            a = parent
        self._mark(a, "path")
        self.t.set("lca", self.tree.label(a))
        return a

    def _climb(self, old: int, new: int) -> None:
        """Show a climber leaving one node for another."""
        self._mark(old, "visited")
        self._mark(new, "active")

    def _mark(self, node: int, state: str) -> None:
        self.tree.mark_node(node, state)
        if node not in self.marked:
            self.marked.append(node)


def run(input: dict, t: Tracer) -> None:
    tree = t.graph("tree", input["tree"])
    lifting = BinaryLifting(t, tree, input["root"])
    for a, b in input["queries"]:
        lifting.lca(a, b)
