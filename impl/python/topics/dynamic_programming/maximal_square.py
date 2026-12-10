"""Maximal square: the largest square of 1s in a 0/1 matrix, from the squares that end one step up and left."""

from algoviz import TracedGrid, Tracer


def maximal_square(matrix: TracedGrid, t: Tracer) -> tuple[int, int, int]:
    """Return (side, row, col): the side of a largest all-1 square and the cell at its bottom-right corner."""
    rows, cols = matrix.rows(), matrix.cols()
    side = t.table("side", [str(r) for r in range(rows)], [str(c) for c in range(cols)])
    best, best_r, best_c = 0, -1, -1
    for r in range(rows):
        for c in range(cols):
            if matrix.get(r, c) == 0:
                side.set(r, c, 0)  # no square can end on a 0
                continue
            if r == 0 or c == 0:
                side.set(r, c, 1)  # on the top or left edge only the 1 by 1 square fits
            else:
                up = side.get(r - 1, c)
                left = side.get(r, c - 1)
                diagonal = side.get(r - 1, c - 1)
                # The square ending here is one bigger than the smallest of the three it overlaps.
                side.set(r, c, 1 + min(up, left, diagonal))
            if side.value(r, c) > best:
                best, best_r, best_c = side.value(r, c), r, c
                t.set("largest side", best)

    if best == 0:
        t.note("The matrix holds no 1: there is no square")
        return 0, -1, -1
    side.mark(best_r, best_c, "done")
    for r in range(best_r - best + 1, best_r + 1):
        for c in range(best_c - best + 1, best_c + 1):
            matrix.mark(r, c, "path")
    return best, best_r, best_c


def run(input: dict, t: Tracer) -> None:
    maximal_square(t.grid("matrix", input["matrix"]), t)
