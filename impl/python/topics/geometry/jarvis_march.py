"""Jarvis march (gift wrapping): the convex hull of a set of points, found one corner at a time."""

from algoviz import TracedPlane, Tracer


def name(i: int) -> str:
    """Point names: A, B, ..., Z, then A1, B1, ..."""
    letter = chr(ord("A") + i % 26)
    return letter if i < 26 else letter + str(i // 26)


def cross(plane: TracedPlane, o: int, a: int, b: int) -> float:
    """Twice the signed area of the triangle o, a, b.

    Positive when b lies to the left of the line from o through a, negative when it lies to the
    right, zero when the three points lie on one line.
    """
    ax = plane.x(a) - plane.x(o)
    ay = plane.y(a) - plane.y(o)
    bx = plane.x(b) - plane.x(o)
    by = plane.y(b) - plane.y(o)
    return ax * by - ay * bx


def distance2(plane: TracedPlane, a: int, b: int) -> float:
    """The squared distance between two points: enough to tell which of two is farther."""
    dx = plane.x(b) - plane.x(a)
    dy = plane.y(b) - plane.y(a)
    return dx * dx + dy * dy


def leftmost(plane: TracedPlane, points: list[int]) -> int:
    """The leftmost point, and the lowest of those if several are equally far left. It is always a corner."""
    best = points[0]
    for p in points[1:]:
        if plane.x(p) < plane.x(best) or (plane.x(p) == plane.x(best) and plane.y(p) < plane.y(best)):
            best = p
    return best


def edge(plane: TracedPlane, a: int, b: int) -> list[tuple[float, float]]:
    """The two ends of the segment from a to b, for drawing it."""
    return [(plane.x(a), plane.y(a)), (plane.x(b), plane.y(b))]


def jarvis_march(plane: TracedPlane, t: Tracer, points: list[int]) -> list[int]:
    """Return the corners of the convex hull, counter-clockwise from the leftmost point.

    The points must be distinct.
    """
    start = leftmost(plane, points)
    hull = [start]
    plane.mark(start, "done")
    plane.path("hull", [(plane.x(start), plane.y(start))], state="done")
    tests = 0
    current = start
    while len(points) > 1:
        # Guess any other point, then let every point to the right of the guessed edge replace the guess.
        candidate = points[0] if points[0] != current else points[1]
        plane.path("candidate edge", edge(plane, current, candidate), state="active")
        for q in points:
            if q == current or q == candidate:
                continue
            plane.pair(candidate, q)
            turn = cross(plane, current, candidate, q)
            tests += 1
            # On the same line the farther point wins: the nearer one is on the edge, not a corner.
            farther = distance2(plane, current, q) > distance2(plane, current, candidate)
            if turn < 0 or (turn == 0 and farther):
                candidate = q
                plane.path("candidate edge", edge(plane, current, candidate), state="active")
        # Nothing lies to the right of this edge, so it is an edge of the hull.
        t.set("turn tests", tests)
        plane.extend("hull", plane.x(candidate), plane.y(candidate))
        if candidate == start:
            break  # wrapped all the way round
        hull.append(candidate)
        plane.mark(candidate, "done")
        current = candidate
    plane.path("candidate edge", [])
    t.set("corners", len(hull))
    return hull


def run(input: dict, t: Tracer) -> None:
    plane = t.plane("plane", input["plane"])
    points = [plane.add(x, y, name(i)) for i, (x, y) in enumerate(input["points"])]
    jarvis_march(plane, t, points)
