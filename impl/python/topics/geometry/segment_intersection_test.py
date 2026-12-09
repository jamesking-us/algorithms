"""Do two line segments intersect? Four orientation tests, and a special case for points on one line."""

from algoviz import TracedPlane, Tracer

WORDS = {1: "left turn", -1: "right turn", 0: "collinear"}


def orientation(plane: TracedPlane, t: Tracer, triple: str, a: int, b: int, c: int) -> int:
    """Which way the walk a -> b -> c turns: 1 left (counter-clockwise), -1 right, 0 not at all.

    It is the sign of a cross product: twice the signed area of the triangle a, b, c.
    """
    plane.pair(b, c)
    abx = plane.x(b) - plane.x(a)
    aby = plane.y(b) - plane.y(a)
    acx = plane.x(c) - plane.x(a)
    acy = plane.y(c) - plane.y(a)
    turn = abx * acy - aby * acx
    sign = 1 if turn > 0 else -1 if turn < 0 else 0
    t.set(triple, WORDS[sign])
    return sign


def on_segment(plane: TracedPlane, a: int, b: int, c: int) -> bool:
    """Given that c is on the line through a and b: is it on the segment, between a and b?"""
    within_x = min(plane.x(a), plane.x(b)) <= plane.x(c) <= max(plane.x(a), plane.x(b))
    within_y = min(plane.y(a), plane.y(b)) <= plane.y(c) <= max(plane.y(a), plane.y(b))
    return within_x and within_y


def segments_intersect(plane: TracedPlane, t: Tracer, p: int, q: int, r: int, s: int) -> bool:
    """Do the segments pq and rs have at least one point in common?"""
    pqr = orientation(plane, t, "PQR", p, q, r)
    pqs = orientation(plane, t, "PQS", p, q, s)
    rsp = orientation(plane, t, "RSP", r, s, p)
    rsq = orientation(plane, t, "RSQ", r, s, q)

    # The general case: each segment has its two ends strictly on opposite sides of the other's line.
    if pqr * pqs < 0 and rsp * rsq < 0:
        t.note("R and S are on opposite sides of PQ, and P and Q on opposite sides of RS: the segments cross")
        return True
    # The special cases: an end on the other segment's line counts only if it is on the segment itself.
    if pqr == 0 and on_segment(plane, p, q, r):
        t.note("R is on the line PQ and between P and Q: the segments intersect")
        return True
    if pqs == 0 and on_segment(plane, p, q, s):
        t.note("S is on the line PQ and between P and Q: the segments intersect")
        return True
    if rsp == 0 and on_segment(plane, r, s, p):
        t.note("P is on the line RS and between R and S: the segments intersect")
        return True
    if rsq == 0 and on_segment(plane, r, s, q):
        t.note("Q is on the line RS and between R and S: the segments intersect")
        return True
    t.note("Neither segment crosses the other or has an end on it: the segments do not intersect")
    return False


def run(input: dict, t: Tracer) -> None:
    plane = t.plane("plane", input["plane"])
    for number, pair in enumerate(input["pairs"], start=1):
        t.set("case", pair["case"])
        p, q, r, s = (plane.add(x, y, label) for (x, y), label in zip(pair["points"], "PQRS"))
        first = [(plane.x(p), plane.y(p)), (plane.x(q), plane.y(q))]
        second = [(plane.x(r), plane.y(r)), (plane.x(s), plane.y(s))]
        plane.path(f"segment PQ of pair {number}", first)
        plane.path(f"segment RS of pair {number}", second)
        verdict = "done" if segments_intersect(plane, t, p, q, r, s) else "rejected"
        plane.path(f"segment PQ of pair {number}", first, state=verdict)
        plane.path(f"segment RS of pair {number}", second, state=verdict)
