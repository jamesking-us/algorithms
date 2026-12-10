"""Xiaolin Wu's line: an anti-aliased line that lights two pixels in every column, in proportion.

Step one pixel at a time along the axis the line covers more of, as Bresenham does. In each
column the true line passes between two pixels; light both, each with the share of the line
that is nearer to it. The fractional part of the line's height decides the split.
"""

import math

from algoviz import TracedGrid, Tracer


def plot(wu: TracedGrid, x: int, y: int, coverage: float) -> None:
    """Add `coverage` of ink to pixel (x, y). y grows upward, so row 0 is the top.

    Ink already there (from another line) is kept: the new ink covers the share of the pixel
    that is still blank, so a pixel never gets brighter than 1.
    """
    r = wu.rows() - 1 - y
    if coverage <= 0.0 or r < 0 or r >= wu.rows() or x < 0 or x >= wu.cols():
        return
    old = wu.get_real(r, x)
    brightness = old + coverage - old * coverage
    wu.set_real(r, x, brightness)
    wu.mark(r, x, "done" if brightness >= 0.5 else "visited")


def wu_line(wu: TracedGrid, jagged: TracedGrid, t: Tracer, x0: int, y0: int, x1: int, y1: int) -> None:
    """Draw the line from (x0, y0) to (x1, y1) into `wu`, and the one-pixel-per-column line into `jagged`."""
    # Walk along the longer axis, left to right. A steep line is drawn with x and y swapped.
    steep = abs(y1 - y0) > abs(x1 - x0)
    if steep:
        x0, y0, x1, y1 = y0, x0, y1, x1
    if x0 > x1:
        x0, y0, x1, y1 = x1, y1, x0, y0
    dx = x1 - x0
    dy = y1 - y0
    t.set("gradient", dy / dx if dx != 0 else 0.0)

    for x in range(x0, x1 + 1):
        # Where the true line crosses this column. The product is a whole number, so the end lands exactly.
        y = y0 + (dy * (x - x0)) / dx if dx != 0 else float(y0)
        below = math.floor(y)
        fraction = y - below
        t.set("y", y)
        # The pixel below gets the share the line is far from the one above, and vice versa.
        a, b = (below, x) if steep else (x, below)
        plot(wu, a, b, 1.0 - fraction)
        a, b = (below + 1, x) if steep else (x, below + 1)
        plot(wu, a, b, fraction)
        # Bresenham lights only the nearer of the two pixels, at full brightness.
        nearest = below + 1 if fraction > 0.5 else below
        a, b = (nearest, x) if steep else (x, nearest)
        r = jagged.rows() - 1 - b
        jagged.set(r, a, 1)
        jagged.mark(r, a, "done")


def run(input: dict, t: Tracer) -> None:
    t.legend("done", "Half covered or more")
    t.legend("visited", "Less than half covered")
    width, height = input["width"], input["height"]
    rows = [str(y) for y in range(height - 1, -1, -1)]
    cols = [str(x) for x in range(width)]
    wu = t.table("anti-aliased", rows, cols)
    jagged = t.table("one pixel per column", rows, cols)
    for x0, y0, x1, y1 in input["lines"]:
        t.note(f"Draw a line from ({x0}, {y0}) to ({x1}, {y1})")
        wu_line(wu, jagged, t, x0, y0, x1, y1)
