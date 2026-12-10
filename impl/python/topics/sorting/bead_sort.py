"""Bead sort (gravity sort): each value is a row of beads on vertical rods; let the beads fall and read the rows."""

from algoviz import TracedArray, TracedGrid, Tracer

BEAD = "●"


def bead_sort(a: TracedArray, beads: TracedGrid, t: Tracer) -> None:
    """Sort a, whose values are non-negative and at most the number of rods (beads.cols())."""
    n = a.size()
    rods = beads.cols()
    # Thread the beads: row i holds a[i] beads, pushed against the left.
    t.note("Thread a[i] beads onto row i, one on each of the first a[i] rods")
    held = [[False] * rods for _ in range(n)]  # held[r][c]: is there a bead at row r on rod c?
    for i in range(n):
        value = a.get(i)
        for c in range(value):
            beads.set_text(i, c, BEAD)
            held[i][c] = True
    # Let the beads fall: on every rod they slide down and pile up at the bottom.
    t.note("Let the beads fall: on each rod they slide down and pile up from the bottom row")
    for c in range(rods):
        t.set("rod", c + 1)
        count = 0
        for r in range(n):
            if held[r][c]:
                count += 1
        t.set("beads on the rod", count)
        for r in range(n):
            below = r >= n - count  # after the fall the bottom `count` rows of the rod hold a bead
            if held[r][c] and not below:
                beads.clear(r, c)
            elif below and not held[r][c]:
                beads.set_text(r, c, BEAD)
            held[r][c] = below
    t.set("rod", None)
    t.set("beads on the rod", None)
    # Read the rows from the top: each row now holds the next smallest value.
    t.note("Read the rows from the top: count the beads in each")
    for r in range(n):
        count = 0
        while count < rods and held[r][count]:
            count += 1
        a.set(r, count)
        a.mark(r, "done")


def run(input: dict, t: Tracer) -> None:
    values = input["values"]
    rods = max(values) if values else 0
    a = t.array("a", values)
    beads = t.table("beads", [str(i) for i in range(len(values))], [str(c + 1) for c in range(rods)])
    bead_sort(a, beads, t)
