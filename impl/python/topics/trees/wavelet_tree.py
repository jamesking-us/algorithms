"""A wavelet tree: one bit per value per level says which half of the alphabet the value is in, and counting bits answers rank and k-th smallest queries on any range in O(log sigma)."""

from algoviz import Tracer


def ordinal(k: int) -> str:
    """1st, 2nd, 3rd, 4th, ..., 11th, 12th, 13th, ..., 21st."""
    if 11 <= k % 100 <= 13:
        return f"{k}th"
    return str(k) + {1: "st", 2: "nd", 3: "rd"}.get(k % 10, "th")


class WaveletTree:
    """A wavelet tree over values in 0..sigma-1, sigma a power of two, stored level by level.

    Level 0 is the sequence. A node splits its values by one bit, the most significant first:
    bit 0 sends a value to the left child, bit 1 to the right, keeping their order. Laid out
    level by level, every node is a contiguous stretch of its level, with the left child's
    values first. Row "bits d" holds each value's bit at level d, and "ones d" counts the ones
    in "bits d" before each position, so that the ones in any stretch take two reads.
    """

    def __init__(self, t: Tracer, sigma: int, values: list[int]) -> None:
        self.t = t
        self.n = len(values)
        self.levels = 0
        while (1 << self.levels) < sigma:
            self.levels += 1
        rows = []
        for d in range(self.levels):
            rows += [f"level {d}", f"bits {d}", f"ones {d}"]
        rows.append(f"level {self.levels}")
        self.table = t.table("levels", rows, [str(i) for i in range(self.n + 1)])
        self.marked: list[tuple[int, int]] = []  # cells the last query marked
        self._build(values)

    def _level(self, d: int) -> int:
        return 3 * d

    def _bits(self, d: int) -> int:
        return 3 * d + 1

    def _ones(self, d: int) -> int:
        return 3 * d + 2

    def _build(self, values: list[int]) -> None:
        self.t.note("Level 0 is the sequence itself")
        for i in range(self.n):
            self.table.set(self._level(0), i, values[i])
        nodes = [(0, self.n)]
        for d in range(self.levels):
            shift = self.levels - 1 - d
            self.t.note(f"Level {d}: bit {shift} of each value; 0 goes left, 1 goes right")
            self.table.set(self._ones(d), 0, 0)
            ones = 0
            for i in range(self.n):
                value = self.table.get(self._level(d), i)
                bit = (value >> shift) & 1
                self.table.set(self._bits(d), i, bit)
                ones += bit
                self.table.set(self._ones(d), i + 1, ones)
            # Each node passes its 0s, then its 1s, to the next level, each group in its order.
            children = []
            for start, end in nodes:
                at = start
                for want in (0, 1):
                    first = at
                    for i in range(start, end):
                        if self.table.value(self._bits(d), i) == want:
                            self.table.set(self._level(d + 1), at, self.table.value(self._level(d), i))
                            at += 1
                    children.append((first, at))
            nodes = children
        self.t.note(f"Level {self.levels} holds the values in sorted order")

    def kth_smallest(self, lo: int, hi: int, k: int) -> int:
        """The k-th smallest (k from 1) of values[lo..hi]: go left if the range has at least k zeros."""
        self._clear_marks()
        self.t.note(f"The {ordinal(k)} smallest of positions {lo} to {hi}")
        l, r = lo, hi + 1  # the range, as positions start <= l <= r <= end in the current node
        start, end = 0, self.n
        value = 0
        for d in range(self.levels):
            self._mark_range(d, l, r)
            ones_start = self.table.get(self._ones(d), start)
            ones_l = self.table.get(self._ones(d), l)
            ones_r = self.table.get(self._ones(d), r)
            ones_end = self.table.get(self._ones(d), end)
            zeros_here = (r - l) - (ones_r - ones_l)
            zeros_node = (end - start) - (ones_end - ones_start)
            if k <= zeros_here:
                self.t.note(f"Level {d}: {zeros_here} of the range have bit 0, and k = {k} ≤ {zeros_here}: go left")
                l = start + (l - start) - (ones_l - ones_start)  # zeros before l in the node
                r = l + zeros_here
                end = start + zeros_node
            else:
                self.t.note(f"Level {d}: {zeros_here} of the range have bit 0, and k = {k} > {zeros_here}: "
                            f"skip them and go right")
                k -= zeros_here  # the zeros are all smaller
                l = start + zeros_node + (ones_l - ones_start)  # ones before l in the node
                r = l + (ones_r - ones_l)
                start += zeros_node
                value |= 1 << (self.levels - 1 - d)
            self.t.set("k", k)
        self._mark_range(self.levels, l, r, "path")
        self.t.set("answer", value)
        return value

    def rank(self, c: int, lo: int, hi: int) -> int:
        """How many times c occurs in values[lo..hi]: follow c's bits down, keeping the part of the range that matches."""
        self._clear_marks()
        self.t.note(f"How many {c}s in positions {lo} to {hi}")
        l, r = lo, hi + 1
        start, end = 0, self.n
        for d in range(self.levels):
            self._mark_range(d, l, r)
            bit = (c >> (self.levels - 1 - d)) & 1
            ones_start = self.table.get(self._ones(d), start)
            ones_l = self.table.get(self._ones(d), l)
            ones_r = self.table.get(self._ones(d), r)
            ones_end = self.table.get(self._ones(d), end)
            zeros_node = (end - start) - (ones_end - ones_start)
            self.t.note(f"Bit {self.levels - 1 - d} of {c} is {bit}: keep the part of the range with bit {bit}")
            if bit == 0:
                l = start + (l - start) - (ones_l - ones_start)
                r = start + (r - start) - (ones_r - ones_start)
                end = start + zeros_node
            else:
                l = start + zeros_node + (ones_l - ones_start)
                r = start + zeros_node + (ones_r - ones_start)
                start += zeros_node
            self.t.set("count", r - l)
        self._mark_range(self.levels, l, r, "path")
        self.t.set("answer", r - l)
        return r - l

    def _mark_range(self, d: int, l: int, r: int, state: str = "active") -> None:
        """Mark positions l..r-1 of level d: where the query's values are at this level."""
        for i in range(l, r):
            self.table.mark(self._level(d), i, state)
            self.marked.append((self._level(d), i))

    def _clear_marks(self) -> None:
        for row, col in self.marked:
            self.table.mark(row, col, "idle")
        self.marked = []


def apply(tree: WaveletTree, operation: list) -> None:
    name = operation[0]
    if name == "kth_smallest":
        tree.kth_smallest(operation[1], operation[2], operation[3])
    elif name == "rank":
        tree.rank(operation[1], operation[2], operation[3])


def run(input: dict, t: Tracer) -> None:
    tree = WaveletTree(t, input["sigma"], input["values"])
    for operation in input["operations"]:
        apply(tree, operation)
