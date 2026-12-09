"""A segment tree: the sums of a hierarchy of ranges, so that any range can be summed, or a value changed, in O(log n)."""

from algoviz import Tracer


class SegmentTree:
    """Range sums over an array of integers, with point updates.

    The tree is stored in an array: the root is tree[0] and the children of tree[i] are
    tree[2i+1] and tree[2i+2]. The last `leaves` cells are the leaves, and leaf k is values[k].
    """

    def __init__(self, t: Tracer, values: list[int]) -> None:
        self.t = t
        self.n = len(values)
        self.leaves = 1
        while self.leaves < self.n:
            self.leaves *= 2  # a power of two, so that all the leaves are on the bottom level
        self.tree = t.array("tree", [0] * (2 * self.leaves - 1), layout="heap")
        self.values = t.array("values", values)
        self.marked: list[int] = []  # tree nodes the last operation marked
        self.query_shown = False
        self._build()

    def _build(self) -> None:
        """Copy the values into the leaves, then give every parent the sum of its two children."""
        self.t.note("Build: copy the values into the leaves")
        first_leaf = self.leaves - 1
        for k in range(self.n):
            self.tree.set(first_leaf + k, self.values.get(k))
        self.t.note("Then every parent, from the last one back to the root, gets the sum of its two children")
        for node in range(first_leaf - 1, -1, -1):
            left = self.tree.get(2 * node + 1)
            right = self.tree.get(2 * node + 2)
            self.tree.set(node, left + right)

    def range_sum(self, lo: int, hi: int) -> int:
        """The sum of values[lo..hi], both ends included."""
        self._clear_marks()
        self.values.range("query", lo, hi)
        self.query_shown = True
        total = self._sum(0, 0, self.leaves - 1, lo, hi)
        self.t.set("sum", total)
        return total

    def _sum(self, node: int, node_lo: int, node_hi: int, lo: int, hi: int) -> int:
        """The sum of the part of values[lo..hi] that lies under a node. The node stands for values[node_lo..node_hi]."""
        self._show_span(node_lo, node_hi)
        if hi < node_lo or node_hi < lo:
            self._mark(node, "rejected")  # no overlap: nothing under this node is wanted
            return 0
        if lo <= node_lo and node_hi <= hi:
            self._mark(node, "path")  # entirely inside the query: its sum is used whole
            return self.tree.get(node)
        self._mark(node, "active")  # partly inside: ask both children
        mid = (node_lo + node_hi) // 2
        left = self._sum(2 * node + 1, node_lo, mid, lo, hi)
        right = self._sum(2 * node + 2, mid + 1, node_hi, lo, hi)
        return left + right

    def update(self, index: int, value: int) -> None:
        """Set values[index] and repair the sums on the path from its leaf up to the root."""
        self._clear_marks()
        if self.query_shown:
            self.values.range("query", 0, -1)
            self.query_shown = False
        self.values.set(index, value)
        node = self.leaves - 1 + index
        width = 1  # how many values the node stands for
        self._show_span(index, index)
        self._mark(node, "active")
        self.tree.set(node, value)
        while node > 0:
            node = (node - 1) // 2
            width *= 2
            node_lo = index - index % width
            self._show_span(node_lo, node_lo + width - 1)
            self._mark(node, "active")
            left = self.tree.get(2 * node + 1)
            right = self.tree.get(2 * node + 2)
            self.tree.set(node, left + right)

    def _show_span(self, node_lo: int, node_hi: int) -> None:
        """Show which of the values a tree node stands for."""
        self.values.range("node", node_lo, min(node_hi, self.n - 1))

    def _mark(self, node: int, state: str) -> None:
        self.tree.mark(node, state)
        self.marked.append(node)

    def _clear_marks(self) -> None:
        """Remove the marks the previous operation left on the tree."""
        for node in self.marked:
            self.tree.mark(node, "idle")
        self.marked = []

    def to_list(self) -> list[int]:
        """The values, untraced."""
        return self.values.to_list()


def apply(tree: SegmentTree, operation: list) -> None:
    name = operation[0]
    if name == "range_sum":
        tree.range_sum(operation[1], operation[2])
    elif name == "update":
        tree.update(operation[1], operation[2])


def run(input: dict, t: Tracer) -> None:
    tree = SegmentTree(t, input["values"])
    for operation in input["operations"]:
        apply(tree, operation)
