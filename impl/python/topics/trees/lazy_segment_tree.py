"""A segment tree with lazy propagation: add a number to every value in a range, or sum any range, in O(log n)."""

from algoviz import TracedNode, Tracer


class LazySegmentTree:
    """Range sums over an array of integers, with range additions.

    Each node stands for a stretch values[lo..hi] and holds its sum. A node above the leaves
    may also hold a pending addition, its tag (shown beside it): an amount already added to
    every value of the stretch, and so to the node's sum, but not yet to the sums below it.
    Before anything goes below a tagged node, the tag is pushed down to its two children.
    """

    def __init__(self, t: Tracer, values: list[int]) -> None:
        self.t = t
        self.n = len(values)
        self.values = t.array("values", values)
        self.nodes = t.nodes("tree", layout="tree")
        self.pending: list[int] = []  # the tag of each node, by node id
        self.marked: list[TracedNode] = []  # nodes the last operation marked
        t.note("Build: each node gets the sum of its stretch, from its two children")
        self.root = self._build(0, self.n - 1)
        self.nodes.pointer("root", self.root)
        t.note("From here on, values keeps the starting values: additions are recorded only in the tree")

    def _build(self, lo: int, hi: int) -> TracedNode:
        """The subtree for values[lo..hi]."""
        if lo == hi:
            return self._create(self.values.get(lo))
        node = self._create(0)
        mid = (lo + hi) // 2
        left = self._build(lo, mid)
        node.left = left
        right = self._build(mid + 1, hi)
        node.right = right
        left_sum = left.value
        right_sum = right.value
        node.value = left_sum + right_sum
        return node

    def range_add(self, lo: int, hi: int, delta: int) -> None:
        """Add delta to every one of values[lo..hi]."""
        self._start(lo, hi)
        self.t.note(f"Add {delta} to every value from {lo} to {hi}")
        self._add(self.root, 0, self.n - 1, lo, hi, delta)

    def _add(self, node: TracedNode, node_lo: int, node_hi: int, lo: int, hi: int, delta: int) -> None:
        self._show_span(node_lo, node_hi)
        if hi < node_lo or node_hi < lo:
            self._mark(node, "rejected")  # no overlap: nothing here changes
            return
        if lo <= node_lo and node_hi <= hi:
            self._mark(node, "path")  # entirely inside: change the sum, leave a tag for the children, stop
            self._apply(node, node_lo, node_hi, delta)
            return
        self._mark(node, "active")  # partly inside: the children must be right before they are changed
        self._push_down(node, node_lo, node_hi)
        mid = (node_lo + node_hi) // 2
        self._add(node.left, node_lo, mid, lo, hi, delta)
        self._add(node.right, mid + 1, node_hi, lo, hi, delta)
        left_sum = node.left.value
        right_sum = node.right.value
        node.value = left_sum + right_sum

    def range_sum(self, lo: int, hi: int) -> int:
        """The sum of values[lo..hi], both ends included, with every addition so far."""
        self._start(lo, hi)
        total = self._sum(self.root, 0, self.n - 1, lo, hi)
        self.t.set("sum", total)
        return total

    def _sum(self, node: TracedNode, node_lo: int, node_hi: int, lo: int, hi: int) -> int:
        self._show_span(node_lo, node_hi)
        if hi < node_lo or node_hi < lo:
            self._mark(node, "rejected")
            return 0
        if lo <= node_lo and node_hi <= hi:
            self._mark(node, "path")  # its sum already includes its own tag and every tag above it
            return node.value
        self._mark(node, "active")
        self._push_down(node, node_lo, node_hi)
        mid = (node_lo + node_hi) // 2
        left = self._sum(node.left, node_lo, mid, lo, hi)
        right = self._sum(node.right, mid + 1, node_hi, lo, hi)
        return left + right

    def _apply(self, node: TracedNode, node_lo: int, node_hi: int, delta: int) -> None:
        """Add delta to every value under the node: its sum grows by delta per value, and the children are owed delta."""
        old = node.value
        node.value = old + delta * (node_hi - node_lo + 1)
        if node_lo < node_hi:
            self._set_pending(node, self.pending[node.id] + delta)

    def _push_down(self, node: TracedNode, node_lo: int, node_hi: int) -> None:
        """Hand the node's tag to its two children, so that their sums are right."""
        tag = self.pending[node.id]
        if tag == 0:
            return
        self.t.note(f"Push the tag {self._tag_text(tag)} down to both children before going below")
        mid = (node_lo + node_hi) // 2
        self._apply(node.left, node_lo, mid, tag)
        self._apply(node.right, mid + 1, node_hi, tag)
        self._set_pending(node, 0)

    def _set_pending(self, node: TracedNode, tag: int) -> None:
        self.pending[node.id] = tag
        node.note(self._tag_text(tag))

    @staticmethod
    def _tag_text(tag: int) -> str:
        """+3 or -2, or nothing for no tag."""
        if tag == 0:
            return ""
        return f"+{tag}" if tag > 0 else str(tag)

    def _create(self, value: int) -> TracedNode:
        self.pending.append(0)
        return self.nodes.create(value)

    def _start(self, lo: int, hi: int) -> None:
        """Clear the previous operation's marks and show the new range."""
        for node in self.marked:
            node.mark("idle")
        self.marked = []
        self.values.range("query", lo, hi)

    def _show_span(self, node_lo: int, node_hi: int) -> None:
        """Show which of the values a tree node stands for."""
        self.values.range("node", node_lo, node_hi)

    def _mark(self, node: TracedNode, state: str) -> None:
        node.mark(state)
        self.marked.append(node)

    def current(self) -> list[int]:
        """The values with every addition applied, untraced: each leaf plus the tags above it."""
        found: list[int] = []

        def walk(node: TracedNode, owed: int, lo: int, hi: int) -> None:
            if lo == hi:
                found.append(node.peek() + owed)
                return
            owed += self.pending[node.id]
            mid = (lo + hi) // 2
            walk(node.left, owed, lo, mid)
            walk(node.right, owed, mid + 1, hi)

        walk(self.root, 0, 0, self.n - 1)
        return found


def run(input: dict, t: Tracer) -> None:
    tree = LazySegmentTree(t, input["values"])
    for operation in input["operations"]:
        if operation[0] == "add":
            tree.range_add(operation[1], operation[2], operation[3])
        elif operation[0] == "sum":
            tree.range_sum(operation[1], operation[2])
