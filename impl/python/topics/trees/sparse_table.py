"""A sparse table: the minimum of every block whose length is a power of two, so that the minimum of any range is one comparison of two overlapping blocks."""

from algoviz import Tracer


class SparseTable:
    """Range-minimum queries over a fixed array of integers, each answered in O(1).

    sparse[k][i] is the minimum of the 2^k values that start at i: values[i .. i + 2^k - 1].
    log[m] is the largest k with 2^k <= m. A range of length m is covered exactly by two
    blocks of length 2^log[m]: one that starts at its left end and one that ends at its
    right end. They may overlap, which does not matter for a minimum.
    """

    def __init__(self, t: Tracer, values: list[int]) -> None:
        self.t = t
        self.n = len(values)
        self.values = t.array("values", values)
        self.log = t.array("log", [0] * (self.n + 1))
        self.levels = self._build_log()
        rows = [f"len {1 << k}" for k in range(self.levels)]
        self.sparse = t.table("sparse", rows, [str(i) for i in range(self.n)])
        t.legend("path", "Block used")
        self.marked: list[tuple[int, int]] = []  # cells the last query marked
        self._build_table()

    def _build_log(self) -> int:
        """log[1] = 0, and halving a length takes one off its logarithm: log[m] = log[m / 2] + 1.

        Returns the number of rows the table needs: one for each block length 1, 2, 4, ... up to n.
        """
        self.log.mark(0, "rejected")  # no range has length 0
        self.t.note("The log table: log[m] is the largest k with 2^k <= m")
        for m in range(2, self.n + 1):
            half = self.log.get(m // 2)
            self.log.set(m, half + 1)
        return self.log.peek(self.n) + 1

    def _build_table(self) -> None:
        """Row 0 is the values. Each block of row k is two neighbouring blocks of row k - 1."""
        self.t.note("Row len 1: a block of one value is its own minimum")
        for i in range(self.n):
            self.sparse.set(0, i, self.values.get(i))
        for k in range(1, self.levels):
            width = 1 << k
            half = width // 2
            self.t.note(f"Row len {width}: the smaller of two blocks of length {half} from the row above")
            for i in range(self.n - width + 1):
                self.values.range("block", i, i + width - 1)
                left = self.sparse.get(k - 1, i)
                right = self.sparse.get(k - 1, i + half)
                self.sparse.set(k, i, min(left, right))
        self.values.range("block", 0, -1)

    def range_min(self, lo: int, hi: int) -> int:
        """The minimum of values[lo..hi], both ends included: two table reads, whatever the length."""
        self._clear_marks()
        length = hi - lo + 1
        self.values.range("query", lo, hi)
        k = self.log.get(length)
        width = 1 << k
        self.t.note(f"Length {length}: log[{length}] = {k}, so two blocks of length {width}, "
                    f"one from {lo} and one ending at {hi}")
        self.values.range("left", lo, lo + width - 1)
        self.values.range("right", hi - width + 1, hi)
        left = self.sparse.get(k, lo)
        self._mark(k, lo)
        right = self.sparse.get(k, hi - width + 1)
        self._mark(k, hi - width + 1)
        smallest = min(left, right)
        self.t.set("min", smallest)
        return smallest

    def _mark(self, k: int, i: int) -> None:
        self.sparse.mark(k, i, "path")
        self.marked.append((k, i))

    def _clear_marks(self) -> None:
        """Remove the marks the previous query left on the table."""
        for k, i in self.marked:
            self.sparse.mark(k, i, "idle")
        self.marked = []


def run(input: dict, t: Tracer) -> None:
    table = SparseTable(t, input["values"])
    for lo, hi in input["queries"]:
        table.range_min(lo, hi)
