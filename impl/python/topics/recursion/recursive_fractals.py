"""Recursive fractals: shapes drawn by replacing each piece with smaller copies of the whole, down to a set depth.

The Koch curve replaces a segment with four segments a third as long, the middle two bent out at
60 degrees. The Sierpinski triangle replaces a triangle with the three corner triangles of half the
size. The H-tree draws an H and then a half-size H on each of its four tips.
"""

from algoviz import TracedPlane, Tracer, fmath

THIRD_TURN = fmath.PI / 3  # 60 degrees


class Fractals:
    """Draws one fractal on a plane; `t.enter` shows the depth of each call."""

    def __init__(self, plane: TracedPlane, t: Tracer) -> None:
        self.plane = plane
        self.t = t
        self.pieces = 0  # the smallest pieces drawn so far

    def koch(self, x: float, y: float, angle: float, length: float, depth: int) -> tuple[float, float]:
        """Draw a Koch curve from (x, y) heading at `angle`; return where it ends."""
        self.t.enter("koch", depth=depth)
        if depth == 0:
            # A plain segment: walk `length` in the direction of `angle`.
            end_x = x + length * fmath.cos(angle)
            end_y = y + length * fmath.sin(angle)
            self.plane.extend("curve", end_x, end_y)
            self.pieces += 1
            self.t.set("segments", self.pieces)
            self.t.exit()
            return end_x, end_y
        part = length / 3
        # Straight, turn left 60, turn right 120, turn left 60: four copies a third the size.
        x, y = self.koch(x, y, angle, part, depth - 1)
        x, y = self.koch(x, y, angle + THIRD_TURN, part, depth - 1)
        x, y = self.koch(x, y, angle - THIRD_TURN, part, depth - 1)
        x, y = self.koch(x, y, angle, part, depth - 1)
        self.t.exit()
        return x, y

    def sierpinski(self, corners: list[tuple[float, float]], depth: int) -> None:
        """Draw the Sierpinski triangle inside the triangle with these three corners."""
        self.t.enter("sierpinski", depth=depth)
        if depth == 0:
            self.pieces += 1
            self.plane.path(f"triangle {self.pieces}", corners, closed=True, state="path")
            self.t.set("triangles", self.pieces)
            self.t.exit()
            return
        self.plane.path("splitting", corners, closed=True, state="active")
        (ax, ay), (bx, by), (cx, cy) = corners
        ab = ((ax + bx) / 2, (ay + by) / 2)
        bc = ((bx + cx) / 2, (by + cy) / 2)
        ca = ((cx + ax) / 2, (cy + ay) / 2)
        # Keep the three corner triangles; the middle one, upside down, is left empty.
        self.sierpinski([(ax, ay), ab, ca], depth - 1)
        self.sierpinski([ab, (bx, by), bc], depth - 1)
        self.sierpinski([ca, bc, (cx, cy)], depth - 1)
        self.t.exit()

    def h_tree(self, x: float, y: float, size: float, depth: int) -> None:
        """Draw an H centred on (x, y), `size` wide and tall, then a smaller H-tree on each of its four tips."""
        self.t.enter("h_tree", depth=depth)
        half = size / 2
        west = x - half
        east = x + half
        north = y + half
        south = y - half
        self.pieces += 1
        # One stroke: down the left bar, across the middle, up the right bar.
        self.plane.path(f"H {self.pieces}", [(west, north), (west, south), (west, y), (east, y), (east, north), (east, south)],
                        state="path" if depth == 0 else "tree")
        self.t.set("H shapes", self.pieces)
        if depth > 0:
            for tip_x, tip_y in [(west, north), (west, south), (east, north), (east, south)]:
                self.h_tree(tip_x, tip_y, half, depth - 1)
        self.t.exit()


def draw_fractal(plane: TracedPlane, t: Tracer, shape: str, depth: int) -> int:
    """Draw the named fractal at this depth, centred on the plane, and return how many smallest pieces it has."""
    fractals = Fractals(plane, t)
    width = plane.x_max() - plane.x_min()
    middle_x = plane.x_min() + width / 2
    middle_y = plane.y_min() + (plane.y_max() - plane.y_min()) / 2
    rise = fmath.sin(THIRD_TURN)  # the height of an equilateral triangle with sides of 1
    if shape == "koch":
        size = width * 8 / 10
        x = middle_x - size / 2
        y = middle_y - size * rise / 6  # the bump in the middle stands size * rise / 3 high
        plane.extend("curve", x, y)
        fractals.koch(x, y, 0.0, size, depth)
    elif shape == "snowflake":
        # Three Koch curves round a triangle that points down, taken clockwise so that every bump points out.
        size = width * 7 / 10
        x = middle_x - size / 2
        y = middle_y + size * rise / 3
        plane.extend("curve", x, y)
        x, y = fractals.koch(x, y, 0.0, size, depth)
        x, y = fractals.koch(x, y, -2 * THIRD_TURN, size, depth)
        fractals.koch(x, y, 2 * THIRD_TURN, size, depth)
    elif shape == "sierpinski":
        size = width * 8 / 10
        left = middle_x - size / 2
        bottom = middle_y - size * rise / 2
        fractals.sierpinski([(left, bottom), (left + size, bottom), (middle_x, bottom + size * rise)], depth)
        plane.path("splitting", [])
    else:
        fractals.h_tree(middle_x, middle_y, width * 45 / 100, depth)
    return fractals.pieces


def run(input: dict, t: Tracer) -> None:
    plane = t.plane("plane", input["plane"])
    draw_fractal(plane, t, input["shape"], input["depth"])
