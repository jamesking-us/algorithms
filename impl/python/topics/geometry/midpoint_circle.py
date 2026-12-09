"""Midpoint circle: the pixels of a circle from one eighth of it, with integer arithmetic only.

Start at the rightmost point and climb, one row per step, until the circle turns 45 degrees.
In that eighth the circle moves left at most one column per row, so each step asks one
question: is the point halfway between the two candidate columns inside the circle? An integer
decision variable answers it, updated by additions alone. The circle's symmetry gives the other
seven eighths for free.
"""

from algoviz import TracedGrid, Tracer


def light(pixels: TracedGrid, x: int, y: int, state: str) -> None:
    """Light pixel (x, y) if it is on the screen. y grows upward, so row 0 is the top."""
    if 0 <= x < pixels.cols() and 0 <= y < pixels.rows():
        pixels.mark(pixels.rows() - 1 - y, x, state)


def midpoint_circle(pixels: TracedGrid, t: Tracer, cx: int, cy: int, radius: int) -> list[tuple[int, int]]:
    """Light the circle of the given radius around (cx, cy). Returns the offsets computed in the first eighth."""
    x, y = radius, 0
    # d = x(x - 1) + (y + 1)^2 - r^2, kept up to date by additions. It is negative exactly when the
    # point halfway between columns x - 1 and x, one row up, is inside the circle.
    d = 1 - radius
    eighth = []
    while x >= y:
        t.set("d", d)
        # The seven mirror images: swap x and y, change their signs.
        for mx, my in ((y, x), (-y, x), (-x, y), (-x, -y), (-y, -x), (y, -x), (x, -y)):
            light(pixels, cx + mx, cy + my, "done")
        # The pixel the arithmetic chose, last, so that its colour wins where mirror images coincide.
        if 0 <= cx + x < pixels.cols() and 0 <= cy + y < pixels.rows():
            pixels.set(pixels.rows() - 1 - (cy + y), cx + x, d)
        light(pixels, cx + x, cy + y, "path")
        eighth.append((x, y))
        y += 1
        if d < 0:  # the midpoint is inside the circle: stay in this column
            d += 2 * y + 1
        else:  # the midpoint is outside: move one column in
            x -= 1
            d += 2 * (y - x) + 1
    return eighth


def run(input: dict, t: Tracer) -> None:
    t.legend("path", "Computed")
    t.legend("done", "Mirrored")
    size = input["size"]
    pixels = t.table("pixels", [str(y) for y in range(size - 1, -1, -1)], [str(x) for x in range(size)])
    for cx, cy, radius in input["circles"]:
        t.note(f"Draw a circle of radius {radius} around ({cx}, {cy})")
        midpoint_circle(pixels, t, cx, cy, radius)
