"""A Fenwick tree (binary indexed tree): prefix sums and point updates in O(log n), in one plain array."""

from algoviz import Tracer


class FenwickTree:
    """Prefix sums over values[1..n], with point updates. Index 0 is not used.

    tree[i] holds the sum of a block of values that ends at i. The block is as long as the
    lowest set bit of i is worth, `i & -i`: tree[6] covers values[5..6], tree[8] covers values[1..8].
    """

    def __init__(self, t: Tracer, values: list[int]) -> None:
        self.t = t
        self.n = len(values)
        self.digits = max(1, self.n.bit_length())  # binary digits needed to write any index
        self.values = t.array("values", [0] + values)
        self.tree = t.array("tree", [0] * (self.n + 1))
        self.values.mark(0, "rejected")
        self.tree.mark(0, "rejected")
        self.marked: list[int] = []  # tree cells the last operation marked
        self.query_shown = False
        self._build()

    def _build(self) -> None:
        """Start every cell with its own value, then add each finished cell into the next cell that covers it."""
        self.t.note("Build: every cell starts with its own value")
        for i in range(1, self.n + 1):
            self.tree.set(i, self.values.get(i))
        self.t.note("Then each cell, in order, is added into the next longer block that contains it")
        for i in range(1, self.n + 1):
            self._show_block(i)
            parent = i + (i & -i)
            if parent <= self.n:
                block_sum = self.tree.get(i)
                self.tree.set(parent, self.tree.get(parent) + block_sum)

    def prefix_sum(self, i: int) -> int:
        """The sum of values[1..i]."""
        self._clear_marks()
        self.values.range("query", 1, i)
        self.query_shown = True
        total = self._prefix(i, "path")
        self.t.set("sum", total)
        return total

    def range_sum(self, lo: int, hi: int) -> int:
        """The sum of values[lo..hi]: the prefix sum up to hi, less the prefix sum up to lo - 1."""
        self._clear_marks()
        self.values.range("query", lo, hi)
        self.query_shown = True
        upper = self._prefix(hi, "path")
        lower = self._prefix(lo - 1, "rejected")
        self.t.set("sum", f"{upper} - {lower} = {upper - lower}")
        return upper - lower

    def _prefix(self, i: int, state: str) -> int:
        """Add up the blocks that tile values[1..i], from the one ending at i back to the start."""
        total = 0
        while i > 0:
            self._show_block(i)
            total += self.tree.get(i)
            self._mark(i, state)
            i -= i & -i  # drop the lowest set bit: the block that ends where this one begins
        return total

    def add(self, i: int, delta: int) -> None:
        """Add delta to values[i], and to every tree cell whose block contains i."""
        self._clear_marks()
        if self.query_shown:
            self.values.range("query", 0, -1)
            self.query_shown = False
        self.values.set(i, self.values.get(i) + delta)
        while i <= self.n:
            self._show_block(i)
            self.tree.set(i, self.tree.get(i) + delta)
            self._mark(i, "active")
            i += i & -i  # add the lowest set bit: the next longer block that contains this one

    def _show_block(self, i: int) -> None:
        """Show i in binary and the block of values that tree[i] covers."""
        low = i & -i
        self.t.set("i", f"{i} (binary {binary(i, self.digits)}), lowest set bit {low}")
        self.values.range("block", i - low + 1, i)

    def _mark(self, i: int, state: str) -> None:
        self.tree.mark(i, state)
        self.marked.append(i)

    def _clear_marks(self) -> None:
        """Remove the marks the previous operation left on the tree."""
        for i in self.marked:
            self.tree.mark(i, "idle")
        self.marked = []

    def to_list(self) -> list[int]:
        """The values, without the unused slot 0, untraced."""
        return self.values.to_list()[1:]


def binary(i: int, digits: int) -> str:
    """i written in binary, with leading zeros up to `digits` digits."""
    return format(i, f"0{digits}b")


def apply(tree: FenwickTree, operation: list) -> None:
    name = operation[0]
    if name == "prefix_sum":
        tree.prefix_sum(operation[1])
    elif name == "range_sum":
        tree.range_sum(operation[1], operation[2])
    elif name == "add":
        tree.add(operation[1], operation[2])


def run(input: dict, t: Tracer) -> None:
    tree = FenwickTree(t, input["values"])
    for operation in input["operations"]:
        apply(tree, operation)
