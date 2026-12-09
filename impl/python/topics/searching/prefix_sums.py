"""Prefix sums answer range-sum queries in O(1); difference arrays apply range updates in O(1)."""

from algoviz import TracedArray, TracedGrid, Tracer


def build_prefix(values: TracedArray, prefix: TracedArray) -> None:
    """prefix[i] becomes values[0] + ... + values[i-1]; prefix[0] is 0."""
    prefix.set(0, 0)
    for i in range(values.size()):
        value = values.get(i)
        before = prefix.get(i)
        prefix.set(i + 1, before + value)


def range_sum(values: TracedArray, prefix: TracedArray, t: Tracer, lo: int, hi: int) -> int:
    """values[lo] + ... + values[hi], from two entries of the prefix array."""
    values.range("query", lo, hi)
    prefix.pointer("hi + 1", hi + 1)
    prefix.pointer("lo", lo)
    upto_hi = prefix.get(hi + 1)
    before_lo = prefix.get(lo)
    total = upto_hi - before_lo
    t.set("sum", total)
    return total


def apply_updates(values: TracedArray, t: Tracer, updates: list[list[int]]) -> None:
    """Add delta to values[lo .. hi] for each update [lo, hi, delta], at O(1) per update."""
    n = values.size()
    diff = t.array("difference", [0] * (n + 1))
    # diff[i] = values[i] - values[i-1]: the values are the prefix sums of diff.
    previous = 0
    for i in range(n):
        value = values.get(i)
        diff.set(i, value - previous)
        previous = value
    for lo, hi, delta in updates:
        t.set("delta", delta)
        values.range("update", lo, hi)
        start = diff.get(lo)
        diff.set(lo, start + delta)  # from lo on, everything rises by delta
        stop = diff.get(hi + 1)
        diff.set(hi + 1, stop - delta)  # and from hi + 1 on it falls back
    values.range("update", 1, 0)
    # One pass of prefix sums turns the differences back into values.
    running = 0
    for i in range(n):
        step = diff.get(i)
        running += step
        values.set(i, running)


def build_prefix_2d(table: TracedGrid, prefix: TracedGrid) -> None:
    """prefix[r][c] becomes the sum of the table's top-left r rows by c columns."""
    for r in range(table.rows() + 1):
        prefix.set(r, 0, 0)
    for c in range(1, table.cols() + 1):
        prefix.set(0, c, 0)
    for r in range(1, table.rows() + 1):
        for c in range(1, table.cols() + 1):
            cell = table.get(r - 1, c - 1)
            above = prefix.get(r - 1, c)
            left = prefix.get(r, c - 1)
            corner = prefix.get(r - 1, c - 1)  # counted twice, in above and in left
            prefix.set(r, c, cell + above + left - corner)


def rectangle_sum(table: TracedGrid, prefix: TracedGrid, t: Tracer, query: list[int]) -> int:
    """The sum of table[r1 .. r2][c1 .. c2], from four corners of the prefix table."""
    r1, c1, r2, c2 = query
    for r in range(r1, r2 + 1):
        for c in range(c1, c2 + 1):
            table.mark(r, c, "frontier")
    whole = prefix.get(r2 + 1, c2 + 1)
    prefix.mark(r2 + 1, c2 + 1, "path")
    above = prefix.get(r1, c2 + 1)
    prefix.mark(r1, c2 + 1, "rejected")
    left = prefix.get(r2 + 1, c1)
    prefix.mark(r2 + 1, c1, "rejected")
    corner = prefix.get(r1, c1)
    prefix.mark(r1, c1, "path")  # subtracted twice, so added back once
    total = whole - above - left + corner
    t.set("sum", total)
    return total


def clear_rectangle(table: TracedGrid, prefix: TracedGrid, query: list[int]) -> None:
    r1, c1, r2, c2 = query
    for r in range(r1, r2 + 1):
        for c in range(c1, c2 + 1):
            table.mark(r, c, "idle")
    prefix.mark(r2 + 1, c2 + 1, "idle")
    prefix.mark(r1, c2 + 1, "idle")
    prefix.mark(r2 + 1, c1, "idle")
    prefix.mark(r1, c1, "idle")


def numbered(count: int) -> list[str]:
    return [str(i) for i in range(count)]


def run(input: dict, t: Tracer) -> None:
    if "values" in input:
        values = t.array("values", input["values"])
        if input["queries"]:
            prefix = t.array("prefix", [0] * (values.size() + 1))
            build_prefix(values, prefix)
            for lo, hi in input["queries"]:
                range_sum(values, prefix, t, lo, hi)
            values.range("query", 1, 0)
        if input["updates"]:
            apply_updates(values, t, input["updates"])
    if "table" in input:
        table = t.grid("table", input["table"])
        prefix_table = t.table("prefix", numbered(table.rows() + 1), numbered(table.cols() + 1))
        build_prefix_2d(table, prefix_table)
        for i, query in enumerate(input["rectangles"]):
            if i > 0:
                clear_rectangle(table, prefix_table, input["rectangles"][i - 1])
            rectangle_sum(table, prefix_table, t, query)
