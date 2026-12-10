"""Half-plane intersection: the region on the left of every one of n directed lines, in O(n log n).

Sort the lines by direction. Then go through them in that order, keeping a deque of the lines
that still bound the region. A new line can make the corner at either end of the deque
infeasible: pop that end, and repeat. Finally trim the ends against each other. The corners
between neighbouring lines in the deque are the corners of the region.
"""

from functools import cmp_to_key

from algoviz import TracedPlane, TracedText, Tracer

EPS = 1e-9  # how far outside a half-plane a point must be to count as outside it


class HalfPlane:
    """The points to the left of the directed line through (px, py) with direction (dx, dy)."""

    def __init__(self, name: str, px: float, py: float, dx: float, dy: float) -> None:
        self.name = name
        self.px, self.py, self.dx, self.dy = px, py, dx, dy

    def outside(self, x: float, y: float) -> bool:
        """Is (x, y) strictly to the right of the line?"""
        return self.dx * (y - self.py) - self.dy * (x - self.px) < -EPS


def upper(h: HalfPlane) -> bool:
    """Does the direction point into the upper half (angles from 0 up to, not including, 180 degrees)?"""
    return h.dy > 0 or (h.dy == 0 and h.dx > 0)


def by_direction(a: HalfPlane, b: HalfPlane) -> int:
    """Order by the angle of the direction, counter-clockwise from the positive x axis, without computing it."""
    if upper(a) != upper(b):
        return -1 if upper(a) else 1
    turn = a.dx * b.dy - a.dy * b.dx
    if turn != 0:
        return -1 if turn > 0 else 1
    return 0


def meet(a: HalfPlane, b: HalfPlane) -> tuple[float, float]:
    """Where the two lines cross. They must not be parallel."""
    t = ((b.px - a.px) * b.dy - (b.py - a.py) * b.dx) / (a.dx * b.dy - a.dy * b.dx)
    return a.px + t * a.dx, a.py + t * a.dy


def parallel(a: HalfPlane, b: HalfPlane) -> bool:
    return a.dx * b.dy - a.dy * b.dx == 0


def show_chain(plane: TracedPlane, deque: list[HalfPlane], closed: bool) -> None:
    """Draw the corners between neighbouring lines in the deque: the boundary of the region so far."""
    corners = [meet(deque[k], deque[k + 1]) for k in range(len(deque) - 1)]
    if closed:
        corners.append(meet(deque[-1], deque[0]))
    plane.path("region", corners, closed=closed, state="done" if closed else "active")


def intersect(plane: TracedPlane, text: TracedText, t: Tracer, lines: list[HalfPlane]) -> list[tuple[float, float]]:
    """Return the corners of the region inside every half-plane, counter-clockwise; empty if there is none."""
    order = sorted(range(len(lines)), key=cmp_to_key(lambda i, j: by_direction(lines[i], lines[j]) or i - j))
    deque: list[HalfPlane] = []
    for i in order:
        h = lines[i]
        plane.path(h.name, line_ends(plane, h), state="pivot")
        # A corner at either end of the deque that lies outside the new half-plane is cut off.
        while len(deque) >= 2 and h.outside(*meet(deque[-1], deque[-2])):
            drop(plane, deque.pop())
            text.remove(len(deque))
            show_chain(plane, deque, False)
        while len(deque) >= 2 and h.outside(*meet(deque[0], deque[1])):
            drop(plane, deque.pop(0))
            text.remove(0)
            show_chain(plane, deque, False)
        if deque and parallel(h, deque[-1]):
            if h.dx * deque[-1].dx + h.dy * deque[-1].dy < 0:
                t.note(f"{h.name} faces {deque[-1].name} with nothing between them: the region is empty")
                return finish(plane, t, [])
            if not h.outside(deque[-1].px, deque[-1].py):
                drop(plane, h)  # the same direction, but further out: it adds nothing
                continue
            drop(plane, deque.pop())  # the same direction, further in: it replaces the last line
            text.remove(len(deque))
        deque.append(h)
        text.append(h.name)
        plane.path(h.name, line_ends(plane, h), state="active")
        show_chain(plane, deque, False)

    # The two ends can still cut each other off.
    while len(deque) >= 3 and deque[0].outside(*meet(deque[-1], deque[-2])):
        drop(plane, deque.pop())
        text.remove(len(deque))
        show_chain(plane, deque, False)
    while len(deque) >= 3 and deque[-1].outside(*meet(deque[0], deque[1])):
        drop(plane, deque.pop(0))
        text.remove(0)
        show_chain(plane, deque, False)
    if len(deque) < 3 or parallel(deque[-1], deque[0]):
        t.note("Too few lines are left to close a region: it is empty")
        return finish(plane, t, [])
    corners = [meet(deque[k], deque[(k + 1) % len(deque)]) for k in range(len(deque))]
    if area(corners) <= EPS:
        # The sweep assumes the answer has some area; when the lines only touch, what is left is a sliver of nothing.
        t.note("The lines leave at most a point or a segment: no region")
        return finish(plane, t, [])
    show_chain(plane, deque, True)
    return finish(plane, t, corners)


def area(corners: list[tuple[float, float]]) -> float:
    """The area of a polygon whose corners run counter-clockwise (the shoelace formula)."""
    twice = 0.0
    for k in range(len(corners)):
        x0, y0 = corners[k]
        x1, y1 = corners[(k + 1) % len(corners)]
        twice += x0 * y1 - x1 * y0
    return twice / 2.0


def finish(plane: TracedPlane, t: Tracer, corners: list[tuple[float, float]]) -> list[tuple[float, float]]:
    """Report the corners and the area of the region."""
    if not corners:
        plane.path("region", [])
    t.set("corners", len(corners))
    t.set("area", area(corners))
    return corners


def drop(plane: TracedPlane, h: HalfPlane) -> None:
    """A line no longer bounds the region: grey it out."""
    plane.path(h.name, line_ends(plane, h), state="rejected")


def line_ends(plane: TracedPlane, h: HalfPlane) -> list[tuple[float, float]]:
    """Two points far along the line either way, so that the drawing, clipped to the plane, crosses it."""
    span = plane.x_max() - plane.x_min() + plane.y_max() - plane.y_min()
    reach = span / max(abs(h.dx), abs(h.dy))
    return [(h.px - reach * h.dx, h.py - reach * h.dy), (h.px + reach * h.dx, h.py + reach * h.dy)]


def run(input: dict, t: Tracer) -> None:
    t.legend("pivot", "Line being added")
    t.legend("active", "Line in the deque")
    t.legend("rejected", "Line dropped")
    t.legend("done", "Region")
    plane = t.plane("plane", input["plane"])
    lines = []
    for k, (x0, y0, x1, y1) in enumerate(input["lines"]):
        h = HalfPlane(chr(ord("A") + k), x0, y0, x1 - x0, y1 - y0)
        lines.append(h)
        plane.path(h.name, line_ends(plane, h))
        plane.add((x0 + x1) / 2.0, (y0 + y1) / 2.0, h.name)
    # The four sides of the plane, counter-clockwise, keep the region bounded.
    x_min, x_max, y_min, y_max = plane.x_min(), plane.x_max(), plane.y_min(), plane.y_max()
    lines.append(HalfPlane("s", x_min, y_min, 1.0, 0.0))
    lines.append(HalfPlane("e", x_max, y_min, 0.0, 1.0))
    lines.append(HalfPlane("n", x_max, y_max, -1.0, 0.0))
    lines.append(HalfPlane("w", x_min, y_max, 0.0, -1.0))
    text = t.text("deque", "")
    intersect(plane, text, t, lines)
