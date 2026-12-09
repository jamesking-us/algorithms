"""Marching squares: draw the contour line where a sampled field crosses a level, one square cell at a time.

The field is known only at the corners of a grid of cells. A corner is inside if its value is at or above the
level. Each cell turns its four corners into a 4-bit case number (top left 8, top right 4, bottom right 2,
bottom left 1), and a table of the 16 cases says which of the cell's edges the contour crosses and how to join
them. Where it crosses an edge is found by linear interpolation between the two corner values. Cases 5 and 10,
two inside corners facing each other diagonally, are ambiguous: the average of the four corners decides whether
the inside corners join through the middle of the cell.
"""

from algoviz import TracedGrid, TracedPlane, Tracer

TOP, RIGHT, BOTTOM, LEFT = 0, 1, 2, 3

# The pairs of edges each case joins with a line. Cases 5 and 10 are given for a middle that is outside;
# `segments` swaps them when the middle is inside.
CASES = [
    [], [(LEFT, BOTTOM)], [(BOTTOM, RIGHT)], [(LEFT, RIGHT)],
    [(TOP, RIGHT)], [(LEFT, BOTTOM), (TOP, RIGHT)], [(TOP, BOTTOM)], [(LEFT, TOP)],
    [(LEFT, TOP)], [(TOP, BOTTOM)], [(LEFT, TOP), (BOTTOM, RIGHT)], [(TOP, RIGHT)],
    [(LEFT, RIGHT)], [(BOTTOM, RIGHT)], [(LEFT, BOTTOM)], [],
]


def case_number(values: list[list[int]], r: int, c: int, level: float) -> int:
    """The cell's four corner bits: top left 8, top right 4, bottom right 2, bottom left 1."""
    case = 0
    if values[r][c] >= level:
        case += 8
    if values[r][c + 1] >= level:
        case += 4
    if values[r + 1][c + 1] >= level:
        case += 2
    if values[r + 1][c] >= level:
        case += 1
    return case


def segments(values: list[list[int]], r: int, c: int, case: int, level: float) -> list[tuple[int, int]]:
    """The edge pairs to join. In the two saddle cases a middle at or above the level joins the inside corners,
    which cuts off the two outside corners instead."""
    if case in (5, 10):
        middle = values[r][c] + values[r][c + 1] + values[r + 1][c + 1] + values[r + 1][c]
        if middle >= 4.0 * level:
            return CASES[15 - case]
    return CASES[case]


def crossing(values: list[list[int]], rows: int, r: int, c: int, edge: int, level: float) -> tuple[float, float]:
    """Where the contour crosses an edge of cell (r, c), interpolated between the edge's two corners. Corner (i, j)
    of the grid is at x = j, y = rows - i, so the picture is the right way up."""
    if edge == TOP:
        r1, c1, r2, c2 = r, c, r, c + 1
    elif edge == RIGHT:
        r1, c1, r2, c2 = r, c + 1, r + 1, c + 1
    elif edge == BOTTOM:
        r1, c1, r2, c2 = r + 1, c, r + 1, c + 1
    else:
        r1, c1, r2, c2 = r, c, r + 1, c
    a = values[r1][c1]
    b = values[r2][c2]
    t = (level - a) / (b - a)
    return c1 + t * (c2 - c1), (rows - r1) + t * ((rows - r2) - (rows - r1))


def marching_squares(plane: TracedPlane, cases: TracedGrid, t: Tracer, values: list[list[int]],
                     level: float) -> int:
    """Visit every cell, record its case and draw its pieces of contour. Returns the number of pieces."""
    rows, cols = len(values) - 1, len(values[0]) - 1
    pieces = 0
    for r in range(rows):
        for c in range(cols):
            plane.path("cell", [(c, rows - r), (c + 1, rows - r), (c + 1, rows - r - 1), (c, rows - r - 1)],
                       closed=True, state="active")
            case = case_number(values, r, c, level)
            cases.set(r, c, case)
            for edge1, edge2 in segments(values, r, c, case, level):
                pieces += 1
                plane.path(f"piece {pieces}", [crossing(values, rows, r, c, edge1, level),
                                               crossing(values, rows, r, c, edge2, level)], state="path")
    plane.path("cell", [])
    t.set("pieces", pieces)
    return pieces


def run(input: dict, t: Tracer) -> None:
    t.legend("done", "Inside (at or above the level)")
    t.legend("active", "Cell being cased")
    t.legend("path", "Contour")
    values = input["values"]
    level = input["level"]
    rows, cols = len(values) - 1, len(values[0]) - 1
    plane = t.plane("field", {"x_min": 0, "x_max": cols, "y_min": 0, "y_max": rows})
    plane.set_field(cols + 1, rows + 1, lambda x, y: values[rows - int(y)][int(x)])
    inside = []
    for i in range(rows + 1):
        for j in range(cols + 1):
            point = plane.add(j, rows - i, str(values[i][j]))
            if values[i][j] >= level:
                inside.append(point)
    plane.mark_all(inside, "done")
    cases = t.grid("cases", {"cells": ["." * cols] * rows})
    t.set("level", level)
    marching_squares(plane, cases, t, values, level)
