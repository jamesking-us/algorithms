"""Chan's algorithm: the convex hull in O(n log h) time, for h corners, by guessing h.

Guess that the hull has at most m corners. Split the points into groups of m, find each group's
hull by Graham scan, and then wrap the whole set as Jarvis march does, but over the small hulls:
the next corner is the best of one tangent per small hull, and each tangent is found by binary
search. If m wrapping steps do not get back to the start, the guess was too small: square it.
"""

from functools import cmp_to_key

from algoviz import TracedPlane, Tracer


def name(i: int) -> str:
    """Point names: A, B, ..., Z, then A1, B1, ..."""
    letter = chr(ord("A") + i % 26)
    return letter if i < 26 else letter + str(i // 26)


def cross(plane: TracedPlane, o: int, a: int, b: int) -> float:
    """Twice the signed area of o, a, b: positive when o -> a -> b turns left, zero when they are in line."""
    ax = plane.x(a) - plane.x(o)
    ay = plane.y(a) - plane.y(o)
    bx = plane.x(b) - plane.x(o)
    by = plane.y(b) - plane.y(o)
    return ax * by - ay * bx


def distance2(plane: TracedPlane, a: int, b: int) -> float:
    dx = plane.x(b) - plane.x(a)
    dy = plane.y(b) - plane.y(a)
    return dx * dx + dy * dy


def lowest(plane: TracedPlane, points: list[int]) -> int:
    """The lowest point, the leftmost of those if several are equally low. It is always a corner."""
    best = points[0]
    for p in points[1:]:
        if plane.y(p) < plane.y(best) or (plane.y(p) == plane.y(best) and plane.x(p) < plane.x(best)):
            best = p
    return best


def graham_scan(plane: TracedPlane, points: list[int]) -> list[int]:
    """The corners of the hull of a few points, counter-clockwise from the lowest (see Graham scan)."""
    pivot = lowest(plane, points)

    def by_angle(a: int, b: int) -> int:
        turn = cross(plane, pivot, a, b)
        if turn != 0:
            return -1 if turn > 0 else 1
        near = distance2(plane, pivot, a)
        far = distance2(plane, pivot, b)
        if near != far:
            return -1 if near < far else 1
        return a - b

    hull = [pivot]
    for p in sorted([p for p in points if p != pivot], key=cmp_to_key(by_angle)):
        while len(hull) >= 2 and cross(plane, hull[-2], hull[-1], p) <= 0:
            hull.pop()
        hull.append(p)
    return hull


def better(plane: TracedPlane, p: int, a: int, b: int) -> bool:
    """Seen from p, is a a better next corner than b? It is if b lies to its left, or in line but nearer."""
    turn = cross(plane, p, a, b)
    return turn > 0 or (turn == 0 and distance2(plane, p, a) > distance2(plane, p, b))


def tangent(plane: TracedPlane, hull: list[int], p: int) -> int:
    """The corner q of a small hull with the whole hull to the left of p -> q, by binary search.

    Walking round the hull, the corners get better (seen from p) up to the tangent and then
    worse: a single valley. Whether a step from corner i to i+1 goes downhill, together with
    whether i beats corner 0, says on which side of the tangent i lies.
    """
    n = len(hull)
    if p in hull:  # p is a corner of this hull: the next corner round is the tangent
        return hull[(hull.index(p) + 1) % n]

    def falls(i: int) -> bool:
        return better(plane, p, hull[(i + 1) % n], hull[i])

    starts_falling = falls(0)
    lo, hi = 1, n  # find the first corner from 1 on that is at or past the tangent; n stands for corner 0
    while lo < hi:
        mid = (lo + hi) // 2
        plane.pair(p, hull[mid])
        if starts_falling:
            past = not (falls(mid) and better(plane, p, hull[mid], hull[0]))
        else:
            past = not falls(mid) and better(plane, p, hull[mid], hull[0])
        if past:
            hi = mid
        else:
            lo = mid + 1
    return hull[lo % n]


def chans_algorithm(plane: TracedPlane, t: Tracer, points: list[int]) -> list[int]:
    """Return the corners of the convex hull, counter-clockwise from the lowest point."""
    n = len(points)
    start = lowest(plane, points)
    m = 4
    attempt = 1
    while True:
        m = min(m, n)
        t.set("attempt", attempt)
        t.set("m", m)
        # Split into groups of m points, in input order, and find the hull of each group.
        groups = [points[k:k + m] for k in range(0, n, m)]
        hulls = []
        plane.mark_all(points, "idle")
        for g, group in enumerate(groups):
            for p in group:
                plane.group(p, g)
            hull = graham_scan(plane, group)
            hulls.append(hull)
            plane.path(f"group {g}", [(plane.x(p), plane.y(p)) for p in hull], closed=True)
            inside = [p for p in group if p not in hull]
            if inside:
                plane.mark_all(inside, "rejected")

        # Wrap: at most m steps, each taking the best of one tangent per small hull.
        wrap = [start]
        plane.mark(start, "path")
        plane.path("wrap", [(plane.x(start), plane.y(start))], state="active")
        for _ in range(m):
            here = wrap[-1]
            candidates = [tangent(plane, hull, here) for hull in hulls]
            others = [q for q in candidates if q not in wrap]
            if others:
                plane.mark_all(others, "frontier")
            best = candidates[0]
            for q in candidates[1:]:
                if better(plane, here, q, best):
                    best = q
            if others:
                plane.mark_all(others, "idle")
            if best == start:
                for g in range(len(groups)):
                    plane.path(f"group {g}", [])
                plane.path("wrap", [])
                plane.path("hull", [(plane.x(p), plane.y(p)) for p in wrap], closed=True, state="done")
                t.set("corners", len(wrap))
                return wrap
            wrap.append(best)
            plane.mark(best, "path")
            plane.extend("wrap", plane.x(best), plane.y(best))

        t.note(f"{m} steps and the wrap is still open: the hull has more than {m} corners")
        for g in range(len(groups)):
            plane.path(f"group {g}", [])
        m = m * m
        attempt += 1


def run(input: dict, t: Tracer) -> None:
    t.legend("rejected", "Inside its group's hull")
    t.legend("frontier", "Tangent from a group")
    t.legend("path", "Corner found")
    t.legend("active", "Wrap so far")
    t.legend("done", "Convex hull")
    plane = t.plane("plane", input["plane"])
    points = [plane.add(x, y, name(i)) for i, (x, y) in enumerate(input["points"])]
    chans_algorithm(plane, t, points)
