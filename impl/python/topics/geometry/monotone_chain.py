"""Andrew's monotone chain: the convex hull from points sorted by x, as a lower and an upper chain."""

from algoviz import TracedPlane, Tracer


def name(i: int) -> str:
    """Point names: A, B, ..., Z, then A1, B1, ..."""
    letter = chr(ord("A") + i % 26)
    return letter if i < 26 else letter + str(i // 26)


def cross(plane: TracedPlane, o: int, a: int, b: int) -> float:
    """Twice the signed area of the triangle o, a, b.

    Positive when the walk o -> a -> b turns left (counter-clockwise), negative when it turns
    right, zero when the three points lie on one line.
    """
    ax = plane.x(a) - plane.x(o)
    ay = plane.y(a) - plane.y(o)
    bx = plane.x(b) - plane.x(o)
    by = plane.y(b) - plane.y(o)
    return ax * by - ay * bx


def turns_left(plane: TracedPlane, t: Tracer, a: int, b: int, c: int) -> bool:
    """The turn test: does the walk a -> b -> c turn left at b?"""
    plane.pair(b, c)
    turn = cross(plane, a, b, c)
    t.set("turn", "left" if turn > 0 else "right" if turn < 0 else "straight")
    return turn > 0


def corners(plane: TracedPlane, points: list[int]) -> list[tuple[float, float]]:
    """Where the points are, for drawing a line through them."""
    return [(plane.x(p), plane.y(p)) for p in points]


def chain(plane: TracedPlane, t: Tracer, order: list[int], label: str, kept: list[int]) -> list[int]:
    """Walk the points in the given order, keeping only left turns: one half of the hull.

    A point popped here is ruled out, unless it is in `kept`, the half found before.
    """
    hull: list[int] = []  # a stack: the last element is the top
    for p in order:
        # While the walk does not turn left at the top of the stack, the top is not a corner: pop it.
        while len(hull) >= 2 and not turns_left(plane, t, hull[-2], hull[-1], p):
            if hull[-1] not in kept:
                plane.mark(hull[-1], "rejected")
            hull.pop()
            plane.path(label, corners(plane, hull), state="active")
        hull.append(p)
        if len(hull) == 1:
            plane.path(label, corners(plane, hull), state="active")
        else:
            plane.extend(label, plane.x(p), plane.y(p))
    plane.path(label, corners(plane, hull), state="done")
    return hull


def monotone_chain(plane: TracedPlane, t: Tracer, points: list[int]) -> list[int]:
    """Return the corners of the convex hull, counter-clockwise from the leftmost point.

    The points must be distinct.
    """
    # Left to right, and bottom to top where x is the same. Every point has its own place.
    order = sorted(points, key=lambda p: (plane.x(p), plane.y(p), p))
    plane.path("sorted order", corners(plane, order))
    if len(order) <= 1:
        hull = order
    else:
        # The lower hull, left to right; then the upper hull, right to left.
        lower = chain(plane, t, order, "lower hull", [])
        plane.mark_all(lower, "done")
        # Points ruled out below may still be corners of the upper hull.
        left_out = [p for p in order if p not in lower]
        if left_out:
            plane.mark_all(left_out, "idle")
        upper = chain(plane, t, order[::-1], "upper hull", lower)
        plane.mark_all(upper, "done")
        # Each chain ends where the other starts: drop the repeats.
        hull = lower[:-1] + upper[:-1]
        plane.path("lower hull", [])
        plane.path("upper hull", [])
    plane.path("sorted order", [])
    plane.path("hull", corners(plane, hull), closed=True, state="done")
    t.set("corners", len(hull))
    return hull


def run(input: dict, t: Tracer) -> None:
    plane = t.plane("plane", input["plane"])
    points = [plane.add(x, y, name(i)) for i, (x, y) in enumerate(input["points"])]
    monotone_chain(plane, t, points)
