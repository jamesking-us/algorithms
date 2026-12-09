"""Bitset: a set of small integers kept as the bits of a few machine words. Adding, removing and
testing touch one bit; union, intersection and difference combine a whole word at a time."""

from algoviz import TracedGrid, Tracer

WORD = 8  # bits per word: 64 on a real machine, 8 here so that every bit fits on screen
VALUE = WORD  # the table's last column holds each word as a number


class Bitsets:
    """Three sets of the integers 0 to universe-1: A, B and C, the result of combining A and B.

    Each set is `words` rows of the table, one per word. Element x lives in word x // WORD, at bit
    x % WORD; the row shows the word's bits, the highest on the left, and then the word as a number.
    """

    NAMES = ["A", "B", "C"]

    def __init__(self, t: Tracer, universe: int, a: list[int], b: list[int]) -> None:
        self.t = t
        self.words = (universe + WORD - 1) // WORD
        # The starting words, worked out before the table is drawn.
        words = [0] * (3 * self.words)
        for s, members in enumerate([a, b]):
            for x in members:
                words[self._row(s, x // WORD)] |= 1 << (x % WORD)
        values = []
        for word in words:
            bits: list[int | None] = [1 if (word >> bit) & 1 else None for bit in range(WORD - 1, -1, -1)]
            values.append(bits + [word])
        rows = [f"{name} word {w}" for name in self.NAMES for w in range(self.words)]
        columns = [str(bit) for bit in range(WORD - 1, -1, -1)] + ["value"]
        self.table: TracedGrid = t.grid("bits", {"values": values, "row_labels": rows, "col_labels": columns})
        self.marked: list[tuple[int, int]] = []

    def _row(self, s: int, w: int) -> int:
        return s * self.words + w

    def _column(self, bit: int) -> int:
        return WORD - 1 - bit

    def _store(self, row: int, word: int) -> None:
        """Write a word back, and show each bit that changed."""
        old = self.table.value(row, VALUE)
        self.table.set(row, VALUE, word)
        for bit in range(WORD):
            mask = 1 << bit
            if (old & mask) != (word & mask):
                if word & mask:
                    self.table.set(row, self._column(bit), 1)
                else:
                    self.table.clear(row, self._column(bit))

    def _mark(self, row: int, bit: int, state: str) -> None:
        self.table.mark(row, self._column(bit), state)
        self.marked.append((row, self._column(bit)))

    def clear_marks(self) -> None:
        for row, column in self.marked:
            self.table.mark(row, column, "idle")
        self.marked = []

    def add(self, s: int, x: int) -> None:
        """Set bit x % WORD of word x // WORD."""
        row = self._row(s, x // WORD)
        word = self.table.get(row, VALUE)
        self._store(row, word | (1 << (x % WORD)))
        self._mark(row, x % WORD, "active")

    def remove(self, s: int, x: int) -> None:
        """Clear bit x % WORD of word x // WORD: AND with a mask that has every other bit set."""
        row = self._row(s, x // WORD)
        word = self.table.get(row, VALUE)
        self._store(row, word & ~(1 << (x % WORD)))
        self._mark(row, x % WORD, "active")

    def contains(self, s: int, x: int) -> bool:
        """Test bit x % WORD of word x // WORD."""
        row = self._row(s, x // WORD)
        word = self.table.get(row, VALUE)
        found = (word >> (x % WORD)) & 1 == 1
        self._mark(row, x % WORD, "path" if found else "rejected")
        return found

    def combine(self, operation: str) -> None:
        """C = A | B, A & B or A & ~B, one word at a time: a single instruction covers WORD elements."""
        for w in range(self.words):
            a = self.table.get(self._row(0, w), VALUE)
            b = self.table.get(self._row(1, w), VALUE)
            if operation == "union":
                word = a | b
            elif operation == "intersection":
                word = a & b
            else:
                word = a & ~b
            self._store(self._row(2, w), word)

    def count(self, s: int) -> int:
        """The number of elements: in each word, clear the lowest set bit until none is left."""
        total = 0
        for w in range(self.words):
            row = self._row(s, w)
            word = self.table.get(row, VALUE)
            while word != 0:
                bit = (word & -word).bit_length() - 1  # the number of zeros below the lowest set bit
                self._mark(row, bit, "done")
                word &= word - 1  # subtracting 1 turns the lowest set bit off and the zeros below it on
                total += 1
                self.t.set("count", total)
        return total

    def members(self, s: int) -> list[int]:
        """The elements of a set in increasing order, untraced."""
        result = []
        for w in range(self.words):
            word = self.table.value(self._row(s, w), VALUE)
            for bit in range(WORD):
                if (word >> bit) & 1:
                    result.append(w * WORD + bit)
        return result


def run(input: dict, t: Tracer) -> None:
    t.legend("active", "Changed")
    t.legend("path", "Present")
    t.legend("rejected", "Absent")
    t.legend("done", "Counted")
    sets = Bitsets(t, input["universe"], input["a"], input["b"])
    for operation in input["operations"]:
        sets.clear_marks()
        name = operation[0]
        if name in ("union", "intersection", "difference"):
            symbol = {"union": "A | B", "intersection": "A & B", "difference": "A & ~B"}[name]
            t.note(f"C = {symbol}: {sets.words} word operations")
            sets.combine(name)
            continue
        s = Bitsets.NAMES.index(operation[1])
        if name == "add":
            sets.add(s, operation[2])
        elif name == "remove":
            sets.remove(s, operation[2])
        elif name == "contains":
            found = sets.contains(s, operation[2])
            t.note(f"{operation[2]} is {'' if found else 'not '}in {operation[1]}")
        else:
            total = sets.count(s)
            t.note(f"{operation[1]} has {total} elements")
