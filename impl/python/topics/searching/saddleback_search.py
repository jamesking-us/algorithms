"""Saddleback search: find a value in a matrix whose rows and columns are sorted, from the top-right corner."""

from algoviz import TracedGrid, Tracer


def saddleback_search(m: TracedGrid, t: Tracer, target: int) -> tuple[int, int]:
    """Return (row, column) of target in m, or (-1, -1) if it is absent.

    Every row of m rises from left to right and every column rises from top to bottom.
    """
    t.set("target", target)
    r, c = 0, m.cols() - 1
    while r < m.rows() and c >= 0:
        value = m.get(r, c)
        if value == target:
            m.mark(r, c, "path")
            return r, c
        if value > target:
            # Everything below in this column is larger still: rule the column out.
            for below in range(r, m.rows()):
                m.mark(below, c, "rejected")
            c -= 1
        else:
            # Everything to the left in this row is smaller still: rule the row out.
            for left in range(c, -1, -1):
                m.mark(r, left, "rejected")
            r += 1
    t.note("The search walked off the matrix: the target is not in it")
    return -1, -1


def run(input: dict, t: Tracer) -> None:
    saddleback_search(t.grid("matrix", input["matrix"]), t, input["target"])
