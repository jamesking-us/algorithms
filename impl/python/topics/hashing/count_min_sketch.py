"""A Count-Min sketch: a small table of counters that says how often each item of a stream
has occurred, never too low and seldom much too high, without storing the items."""

from algoviz import Tracer

PRIME = 2147483647  # 2^31 - 1
# Row r hashes with ((A[r] * code + B[r]) mod PRIME) mod columns: a different function for each row.
A = [742938285, 950706376, 1226874159, 62089911]
B = [11, 23, 37, 59]


def code_of(word: str) -> int:
    """A number computed from every letter of the word, in order."""
    h = 0
    for letter in word:
        h = (h * 31 + ord(letter)) & 0x7FFFFFFF  # keep 31 bits: the same in every language
    return h


class CountMinSketch:
    """Counts of the items of a stream, in `rows` rows of `columns` counters. At most four rows."""

    def __init__(self, t: Tracer, rows: int, columns: int) -> None:
        self.t = t
        self.rows = rows
        self.columns = columns
        row_names = [f"h{row + 1}" for row in range(rows)]
        column_names = [str(column) for column in range(columns)]
        self.counters = t.table("counters", row_names, column_names)  # an empty cell is a counter at zero
        self.touched: list[int] = []  # the columns marked for the last item, one in each row

    def column(self, row: int, word: str) -> int:
        """The hash function of a row: which of the row's counters belongs to the word."""
        return ((A[row] * code_of(word) + B[row]) % PRIME) % self.columns

    def _locate(self, word: str) -> list[int]:
        """Hash the word once for each row and mark its counter in every row."""
        for row in range(len(self.touched)):
            self.counters.mark(row, self.touched[row], "idle")
        self.touched = [self.column(row, word) for row in range(self.rows)]
        listed = ", ".join(str(column) for column in self.touched)
        self.t.set("hash", f"{word}: columns {listed}")
        for row in range(self.rows):
            self.counters.mark(row, self.touched[row], "active")
        return self.touched

    def add(self, word: str) -> None:
        """Count one more occurrence of the word: add one to its counter in every row."""
        columns = self._locate(word)
        for row in range(self.rows):
            self.counters.set(row, columns[row], self.counters.value(row, columns[row]) + 1)

    def estimate(self, word: str) -> int:
        """How often the word was added: the smallest of its counters. Never less than the truth."""
        columns = self._locate(word)
        smallest = self.counters.get(0, columns[0])
        seen = str(smallest)
        for row in range(1, self.rows):
            count = self.counters.get(row, columns[row])
            seen += f", {count}"
            if count < smallest:
                smallest = count
        self.t.set("estimate", f"min({seen}) = {smallest}")
        return smallest

    def to_lists(self) -> list[list[int]]:
        """Every counter, row by row, untraced."""
        return [[self.counters.value(row, column) for column in range(self.columns)] for row in range(self.rows)]


def run(input: dict, t: Tracer) -> None:
    sketch = CountMinSketch(t, input["rows"], input["columns"])
    truth: dict[str, int] = {}  # the exact counts, which the sketch exists to avoid storing
    for name, word in input["operations"]:
        if name == "add":
            sketch.add(word)
            truth[word] = truth.get(word, 0) + 1
        elif name == "estimate":
            estimate = sketch.estimate(word)
            count = truth.get(word, 0)
            if estimate == count:
                t.note(f"{word}: the estimate is {estimate} and the true count is {count}: exact")
            else:
                t.note(f"{word}: the estimate is {estimate} and the true count is {count}: {estimate - count} too high")
