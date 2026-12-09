"""Square-root decomposition: cut an array into blocks of about sqrt(n) values and keep each block's sum, so that a range sum reads O(sqrt n) numbers."""

from algoviz import Tracer


class SqrtDecomposition:
    """Range sums with point updates over blocks of `size` values.

    Block k covers values[k * size .. (k + 1) * size - 1] (the last block may be shorter) and
    blocks[k] is their sum. `size` is the smallest number whose square is at least n.
    """

    def __init__(self, t: Tracer, values: list[int]) -> None:
        self.t = t
        self.n = len(values)
        self.size = 1
        while self.size * self.size < self.n:
            self.size += 1
        self.count = (self.n + self.size - 1) // self.size
        self.values = t.array("values", values)
        self.blocks = t.array("blocks", [0] * self.count)
        self.marked: list[int] = []  # blocks the last operation marked
        self.t.set("block size", self.size)
        self._build()

    def _build(self) -> None:
        """Each block's sum, one block at a time."""
        self.t.note(f"Cut {self.n} values into blocks of {self.size}, and add up each block")
        for k in range(self.count):
            lo, hi = self._block(k)
            self.values.range("block", lo, hi)
            total = 0
            for i in range(lo, hi + 1):
                total += self.values.get(i)
            self.blocks.set(k, total)
        self.values.range("block", 0, -1)

    def _block(self, k: int) -> tuple[int, int]:
        """The first and last positions of block k."""
        return k * self.size, min((k + 1) * self.size, self.n) - 1

    def range_sum(self, lo: int, hi: int) -> int:
        """The sum of values[lo..hi], both ends included."""
        self._clear_marks()
        self.values.range("query", lo, hi)
        first = lo // self.size
        last = hi // self.size
        total = 0
        if first == last:
            self.t.note("Both ends are in one block: add up the values one by one")
            total += self._add_values(first, lo, hi)
        else:
            total += self._add_values(first, lo, self._block(first)[1])
            for k in range(first + 1, last):
                self._mark(k, "path")  # a whole block inside the query: its sum is used as it is
                lo_k, hi_k = self._block(k)
                self.values.range("block", lo_k, hi_k)
                total += self.blocks.get(k)
            total += self._add_values(last, self._block(last)[0], hi)
        self.values.range("block", 0, -1)
        self.t.set("sum", total)
        return total

    def _add_values(self, k: int, lo: int, hi: int) -> int:
        """Part of block k is in the query: add up just those values."""
        self._mark(k, "active")
        self.values.range("block", lo, hi)
        total = 0
        for i in range(lo, hi + 1):
            total += self.values.get(i)
        return total

    def update(self, index: int, value: int) -> None:
        """Set values[index]: its block's sum changes by the difference."""
        self._clear_marks()
        self.values.range("query", 0, -1)
        old = self.values.get(index)
        self.values.set(index, value)
        k = index // self.size
        self._mark(k, "active")
        block_sum = self.blocks.get(k)
        self.blocks.set(k, block_sum + value - old)

    def _mark(self, k: int, state: str) -> None:
        self.blocks.mark(k, state)
        self.marked.append(k)

    def _clear_marks(self) -> None:
        for k in self.marked:
            self.blocks.mark(k, "idle")
        self.marked = []

    def to_list(self) -> list[int]:
        """The values, untraced."""
        return self.values.to_list()


def apply(blocks: SqrtDecomposition, operation: list) -> None:
    name = operation[0]
    if name == "range_sum":
        blocks.range_sum(operation[1], operation[2])
    elif name == "update":
        blocks.update(operation[1], operation[2])


def run(input: dict, t: Tracer) -> None:
    blocks = SqrtDecomposition(t, input["values"])
    for operation in input["operations"]:
        apply(blocks, operation)
