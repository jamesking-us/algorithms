"""Bresenham's line: the pixels nearest a straight line, found with integer additions only.

Step one pixel at a time along the axis the line covers more of. An integer error term tracks
how far the true line has drifted from the pixel being drawn; once the drift passes half a
pixel, take one step along the other axis too. Everything is doubled so the half is an integer.
"""

from algoviz import TracedGrid, Tracer


def light(pixels: TracedGrid, lit: set[tuple[int, int]], x: int, y: int, error: int) -> None:
    """Light pixel (x, y) and write the error term into it. y grows upward, so row 0 is the top."""
    r = pixels.rows() - 1 - y
    pixels.set(r, x, error)
    pixels.mark(r, x, "path" if (x, y) in lit else "done")
    lit.add((x, y))


def bresenham(
    pixels: TracedGrid, t: Tracer, lit: set[tuple[int, int]], x0: int, y0: int, x1: int, y1: int
) -> list[tuple[int, int]]:
    """Light the pixels of the line from (x0, y0) to (x1, y1), in any of the eight octants. Returns them in order."""
    dx, dy = abs(x1 - x0), abs(y1 - y0)
    sx = 1 if x1 >= x0 else -1
    sy = 1 if y1 >= y0 else -1
    # The octant comes down to three choices: which axis is longer, and which way each one runs.
    steep = dy > dx
    major, minor = (dy, dx) if steep else (dx, dy)
    t.set("major axis", "y" if steep else "x")
    t.set("step", f"({sx}, {sy})")
    error = 2 * minor - major  # twice the drift past the half-pixel mark, measured in units of 1 / major
    x, y = x0, y0
    line = []
    for _ in range(major + 1):
        t.set("error", error)
        light(pixels, lit, x, y, error)
        line.append((x, y))
        if error > 0:  # the line has drifted more than half a pixel: step along the minor axis as well
            if steep:
                x += sx
            else:
                y += sy
            error -= 2 * major
        error += 2 * minor
        if steep:
            y += sy
        else:
            x += sx
    return line


def run(input: dict, t: Tracer) -> None:
    t.legend("done", "Lit")
    t.legend("path", "Lit again")
    t.legend("target", "End point")
    width, height = input["width"], input["height"]
    pixels = t.table("pixels", [str(y) for y in range(height - 1, -1, -1)], [str(x) for x in range(width)])
    lit: set[tuple[int, int]] = set()
    for x0, y0, x1, y1 in input["lines"]:
        t.note(f"Draw a line from ({x0}, {y0}) to ({x1}, {y1})")
        pixels.mark(height - 1 - y1, x1, "target")
        bresenham(pixels, t, lit, x0, y0, x1, y1)
