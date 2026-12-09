"""Pascal's triangle: each row of binomial coefficients is built from the row above, every entry the sum of the two above it."""

from algoviz import TracedGrid, Tracer


def build(rows: int, t: Tracer) -> TracedGrid:
    """Fill a table with rows 0 to rows - 1 of the triangle: row n, column k holds C(n, k), the ways to choose k of n.

    rows must be at most 32, so that every entry is below 2^31."""
    labels = [str(k) for k in range(rows)]
    triangle = t.table("triangle", labels, labels)
    for n in range(rows):
        triangle.set(n, 0, 1)  # one way to choose nothing
        for k in range(1, n):
            # Choose k of n: either the last item is left out (k of the n - 1 others) or it is taken (k - 1 of them).
            left = triangle.get(n - 1, k - 1)
            right = triangle.get(n - 1, k)
            triangle.set(n, k, left + right)
        if n > 0:
            triangle.set(n, n, 1)  # one way to choose everything
    return triangle


def row_sums(triangle: TracedGrid, t: Tracer) -> list[int]:
    """Add up each row into a table beside the triangle: row n sums to 2^n."""
    rows = triangle.rows()
    sums = t.table("row sums", [str(n) for n in range(rows)], ["sum"])
    totals = []
    for n in range(rows):
        total = 0
        for k in range(n + 1):
            total += triangle.get(n, k)
        sums.set(n, 0, total)
        totals.append(total)
    t.note(f"Every row sums to a power of two: row {rows - 1} gives {totals[-1]}, the number of subsets of {rows - 1} things")
    return totals


def hockey_stick(triangle: TracedGrid, column: int, last: int, t: Tracer) -> int:
    """Add column `column` from its first entry down to row `last`; the total is the entry below and to the right."""
    total = 0
    for n in range(column, last + 1):
        triangle.mark(n, column, "path")
        total += triangle.get(n, column)
        t.set("total", total)
    triangle.mark(last + 1, column + 1, "target")
    below = triangle.get(last + 1, column + 1)
    t.note(f"C({column}, {column}) + … + C({last}, {column}) = {total} = C({last + 1}, {column + 1}): the hockey stick")
    return below


def shallow_diagonals(triangle: TracedGrid, t: Tracer) -> list[int]:
    """Add the entries on each shallow diagonal, n + k = d, going up and to the right: the totals are Fibonacci numbers."""
    rows = triangle.rows()
    sums = t.table("diagonal sums", [str(d) for d in range(rows)], ["sum"])
    totals = []
    for d in range(rows):
        total = 0
        for k in range(d // 2 + 1):  # row d - k, column k: below the end of the row while k <= d - k
            triangle.mark(d - k, k, "active")
            total += triangle.get(d - k, k)
        sums.set(d, 0, total)
        totals.append(total)
        for k in range(d // 2 + 1):
            triangle.mark(d - k, k, "idle")
    t.note(f"Each diagonal sum is the sum of the two before it: {', '.join(str(s) for s in totals)}")
    return totals


def odd_entries(triangle: TracedGrid, t: Tracer) -> int:
    """Mark the odd entries. Taken modulo 2, the triangle draws Sierpiński's triangle."""
    count = 0
    for n in range(triangle.rows()):
        for k in range(n + 1):
            if triangle.value(n, k) % 2 == 1:  # every entry was just written: look without reading it again
                triangle.mark(n, k, "done")
                count += 1
    t.note(f"{count} of the entries are odd: modulo 2, each row is the one above added to itself shifted by one")
    return count


def run(input: dict, t: Tracer) -> None:
    triangle = build(input["rows"], t)
    show = input["show"]
    if show == "row-sums":
        row_sums(triangle, t)
    elif show == "hockey-stick":
        hockey_stick(triangle, input["column"], input["last"], t)
    elif show == "diagonals":
        shallow_diagonals(triangle, t)
    else:
        odd_entries(triangle, t)
