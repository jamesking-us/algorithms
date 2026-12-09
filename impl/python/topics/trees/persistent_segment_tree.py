"""A persistent segment tree: each point update makes a new version by copying one path of nodes, and every old version can still be queried."""

from algoviz import TracedNode, Tracer


class PersistentSegmentTree:
    """Range sums over every version of an array of integers.

    A node stands for a stretch values[lo..hi] and holds its sum. Nodes are never changed
    once they are finished. An update copies the nodes on the path from a version's root
    down to the changed leaf, about log n of them; each copy links to one new child and
    to one old child that the two versions share. A version is nothing but its root.
    """

    def __init__(self, t: Tracer, values: list[int]) -> None:
        self.t = t
        self.n = len(values)
        self.values = t.array("values", values)
        self.nodes = t.nodes("tree", layout="tree")
        self.roots: list[TracedNode] = []  # the root of each version
        self.marked: list[TracedNode] = []  # nodes the last operation marked
        t.legend("frontier", "New copy")
        t.legend("tree", "Shared")
        t.note("Build version 0: each node gets the sum of its stretch, from its two children")
        self._add_version(self._build(0, self.n - 1))
        t.note("The values show version 0. A new version writes nothing here: only new nodes")

    def _build(self, lo: int, hi: int) -> TracedNode:
        """The subtree for values[lo..hi]."""
        if lo == hi:
            return self.nodes.create(self.values.get(lo))
        node = self.nodes.create(0)
        mid = (lo + hi) // 2
        left = self._build(lo, mid)
        node.left = left
        right = self._build(mid + 1, hi)
        node.right = right
        left_sum = left.value
        right_sum = right.value
        node.value = left_sum + right_sum
        return node

    def update(self, version: int, index: int, value: int) -> int:
        """A new version: `version` with values[index] set to `value`. Returns its number."""
        self._clear_marks()
        self.values.range("query", 0, -1)
        self.t.note(f"Version {len(self.roots)}: version {version} with position {index} set to {value}")
        root = self._update(self.roots[version], 0, self.n - 1, index, value)
        self._add_version(root)
        return len(self.roots) - 1

    def _update(self, old: TracedNode, lo: int, hi: int, index: int, value: int) -> TracedNode:
        """A copy of the old subtree for values[lo..hi] with values[index] changed. Only the path is copied."""
        self._show_span(lo, hi)
        if lo == hi:
            leaf = self.nodes.create(value)
            self._mark(leaf, "frontier")
            return leaf
        copy = self.nodes.create(old.value)  # the same sum for now, and soon the same children but one
        self._mark(copy, "frontier")
        mid = (lo + hi) // 2
        if index <= mid:
            shared = old.right
            copy.right = shared
            self._mark(shared, "tree")
            changed = self._update(old.left, lo, mid, index, value)
            copy.left = changed
        else:
            shared = old.left
            copy.left = shared
            self._mark(shared, "tree")
            changed = self._update(old.right, mid + 1, hi, index, value)
            copy.right = changed
        self._show_span(lo, hi)
        left_sum = copy.left.value
        right_sum = copy.right.value
        copy.value = left_sum + right_sum
        return copy

    def range_sum(self, version: int, lo: int, hi: int) -> int:
        """The sum of values[lo..hi] in the given version, both ends included."""
        self._clear_marks()
        self.values.range("query", lo, hi)
        self.t.note(f"Sum positions {lo} to {hi} in version {version}, starting from its root")
        total = self._sum(self.roots[version], 0, self.n - 1, lo, hi)
        self.t.set("sum", total)
        return total

    def _sum(self, node: TracedNode, node_lo: int, node_hi: int, lo: int, hi: int) -> int:
        self._show_span(node_lo, node_hi)
        if hi < node_lo or node_hi < lo:
            self._mark(node, "rejected")  # no overlap
            return 0
        if lo <= node_lo and node_hi <= hi:
            self._mark(node, "path")  # entirely inside: its sum is used whole
            return node.value
        self._mark(node, "active")
        mid = (node_lo + node_hi) // 2
        left = self._sum(node.left, node_lo, mid, lo, hi)
        right = self._sum(node.right, mid + 1, node_hi, lo, hi)
        return left + right

    def _add_version(self, root: TracedNode) -> None:
        self.nodes.pointer(f"v{len(self.roots)}", root)
        self.roots.append(root)

    def _show_span(self, node_lo: int, node_hi: int) -> None:
        """Show which of the positions a tree node stands for."""
        self.values.range("node", node_lo, node_hi)

    def _mark(self, node: TracedNode, state: str) -> None:
        node.mark(state)
        self.marked.append(node)

    def _clear_marks(self) -> None:
        for node in self.marked:
            node.mark("idle")
        self.marked = []

    def version_values(self, version: int) -> list[int]:
        """The leaves of a version from left to right, untraced."""
        found: list[int] = []

        def walk(node: TracedNode, lo: int, hi: int) -> None:
            if lo == hi:
                found.append(node.peek())
                return
            mid = (lo + hi) // 2
            walk(node.left, lo, mid)
            walk(node.right, mid + 1, hi)

        walk(self.roots[version], 0, self.n - 1)
        return found


def run(input: dict, t: Tracer) -> None:
    tree = PersistentSegmentTree(t, input["values"])
    for operation in input["operations"]:
        if operation[0] == "update":
            tree.update(operation[1], operation[2], operation[3])
        elif operation[0] == "sum":
            tree.range_sum(operation[1], operation[2], operation[3])
