"""Sparse matrix in compressed sparse row (CSR) form: only the nonzero entries are stored, row by
row, in two arrays, with a third saying where each row starts. Built from (row, column, value)
triples in any order with a counting pass, it gives a row's entries and a matrix-vector product
in time proportional to the entries, not to the size of the matrix."""

from algoviz import TracedArray, TracedGrid, Tracer


class CsrMatrix:
    """Row r's entries are values[row_start[r] .. row_start[r+1]-1], in the columns given by the same
    slots of `columns`. row_start has one slot more than there are rows; its last slot is the count."""

    def __init__(self, t: Tracer, rows: int, triples: list[list[int]], matrix: TracedGrid) -> None:
        self.t = t
        self.rows = rows
        self.matrix = matrix  # the dense picture of the matrix, for showing which entry is touched
        count = len(triples)
        self.row_start = t.array("row start", [0] * (rows + 1))
        self.columns = t.array("columns", [0] * count)
        self.values = t.array("values", [0] * count)
        self._build(triples)

    def _build(self, triples: list[list[int]]) -> None:
        """A counting sort of the triples by row."""
        # 1. Count the entries in each row, one slot to the right.
        self.t.note("Count the entries in each row")
        for r, c, _ in triples:
            n = self.row_start.get(r + 1)
            self.row_start.set(r + 1, n + 1)
        # 2. Running totals: now row_start[r] is where row r begins.
        self.t.note("Add up the counts: each row starts where the rows above it end")
        for r in range(1, self.rows + 1):
            before = self.row_start.get(r - 1)
            here = self.row_start.get(r)
            self.row_start.set(r, before + here)
        # 3. Drop each triple into the next free slot of its row, using row_start[r] as the cursor.
        self.t.note("Place each entry in the next free slot of its row")
        for r, c, v in triples:
            self.matrix.mark(r, c, "active")
            k = self.row_start.get(r)
            self.columns.set(k, c)
            self.values.set(k, v)
            self.row_start.set(r, k + 1)
            self.matrix.mark(r, c, "done")
        # 4. Each cursor has moved to where the next row starts: shift them back by one row.
        self.t.note("Each cursor now points where the next row starts: shift them back by one")
        for r in range(self.rows, 0, -1):
            start = self.row_start.get(r - 1)
            self.row_start.set(r, start)
        self.row_start.set(0, 0)

    def row(self, r: int) -> list[tuple[int, int]]:
        """The (column, value) entries of row r, read straight from its slots."""
        start = self.row_start.get(r)
        end = self.row_start.get(r + 1)
        self.columns.range("row", start, end - 1)
        self.values.range("row", start, end - 1)
        entries = []
        for k in range(start, end):
            c = self.columns.get(k)
            v = self.values.get(k)
            self.matrix.mark(r, c, "path")
            entries.append((c, v))
        return entries

    def multiply(self, x: TracedArray, y: TracedArray) -> None:
        """y = A x: each row's sum runs over that row's stored entries only."""
        for r in range(self.rows):
            start = self.row_start.get(r)
            end = self.row_start.get(r + 1)
            self.columns.range("row", start, end - 1)
            self.values.range("row", start, end - 1)
            total = 0
            self.t.set("sum", total)
            for k in range(start, end):
                c = self.columns.get(k)
                v = self.values.get(k)
                xc = x.get(c)
                self.matrix.mark(r, c, "active")
                total += v * xc
                self.t.set("sum", total)
                self.matrix.mark(r, c, "done")
            y.set(r, total)
        self.columns.range("row", 0, -1)
        self.values.range("row", 0, -1)


def run(input: dict, t: Tracer) -> None:
    rows, cols = input["rows"], input["cols"]
    triples = input["triples"]
    dense: list[list[int | None]] = [[None] * cols for _ in range(rows)]
    for r, c, v in triples:
        dense[r][c] = v
    matrix = t.grid("matrix", {"values": dense, "row_labels": [str(r) for r in range(rows)],
                              "col_labels": [str(c) for c in range(cols)]})
    t.set("entries", len(triples))
    csr = CsrMatrix(t, rows, triples, matrix)
    x: TracedArray | None = None
    y: TracedArray | None = None
    for operation in input["operations"]:
        if operation[0] == "row":
            r = operation[1]
            entries = csr.row(r)
            if entries:
                t.note(f"Row {r}: " + ", ".join(f"{v} in column {c}" for c, v in entries))
            else:
                t.note(f"Row {r} is empty: it starts where it ends")
        else:
            if x is None or y is None:
                x = t.array("x", input["vector"])
                y = t.array("y", [0] * rows)
            csr.multiply(x, y)
