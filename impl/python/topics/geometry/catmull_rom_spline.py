"""Catmull-Rom spline: a smooth curve through every control point, built one segment at a time.

The segment from P[i] to P[i+1] is a cubic that leaves P[i] along a tangent taken from its
neighbours P[i-1] and P[i+1], and arrives at P[i+1] along a tangent taken from P[i] and P[i+2].
How far apart the points are counted to be (the knot spacing, |P[i+1] - P[i]| to the power
alpha) decides how much the curve overshoots: alpha 0 is uniform, 1/2 centripetal, 1 chordal.
"""

from algoviz import TracedPlane, Tracer, fmath

STATES = ("done", "path", "target")  # the colour of the curve drawn for each alpha in turn


def name(alpha: float) -> str:
    """The usual names of the three common choices of alpha."""
    if alpha == 0.0:
        return "uniform"
    if alpha == 0.5:
        return "centripetal"
    if alpha == 1.0:
        return "chordal"
    return "other"


def knot_gap(ax: float, ay: float, bx: float, by: float, alpha: float) -> float:
    """|b - a| to the power alpha, as exp(alpha * log(|b - a|^2) / 2). Equal points count as 1 apart."""
    dx = bx - ax
    dy = by - ay
    d2 = dx * dx + dy * dy
    if d2 == 0.0:
        return 1.0
    return fmath.exp(alpha * fmath.log(d2) / 2.0)


def tangent(xs: list[float], ys: list[float], gaps: list[float], i: int, span: float) -> tuple[float, float]:
    """The tangent at point i, scaled to a segment whose knot gap is `span`.

    It blends the chord into i and the chord out of i, each divided by its knot gap. With equal
    gaps it is simply (P[i+1] - P[i-1]) / 2.
    """
    g0 = gaps[i - 1]  # from i-1 to i
    g1 = gaps[i]  # from i to i+1
    tx = (xs[i] - xs[i - 1]) / g0 - (xs[i + 1] - xs[i - 1]) / (g0 + g1) + (xs[i + 1] - xs[i]) / g1
    ty = (ys[i] - ys[i - 1]) / g0 - (ys[i + 1] - ys[i - 1]) / (g0 + g1) + (ys[i + 1] - ys[i]) / g1
    return tx * span, ty * span  # per unit of the segment's own parameter, which runs from 0 to 1


def hermite(p: float, m: float, q: float, n: float, s: float) -> float:
    """The cubic that starts at p with slope m and ends at q with slope n, at s between 0 and 1."""
    s2 = s * s
    s3 = s2 * s
    return (2.0 * s3 - 3.0 * s2 + 1.0) * p + (s3 - 2.0 * s2 + s) * m + (-2.0 * s3 + 3.0 * s2) * q + (s3 - s2) * n


def neighbourhood(control: list[int], seg: int) -> list[int]:
    """The control points steering segment `seg`: its two ends and their outer neighbours."""
    return [control[k] for k in range(max(seg - 1, 0), min(seg + 3, len(control)))]


def catmull_rom(
    plane: TracedPlane, t: Tracer, control: list[int], alpha: float, steps: int, curve: str, state: str
) -> list[tuple[float, float]]:
    """Draw the spline through the control points, `steps` pieces per segment. Returns the points drawn."""
    n = len(control)
    # One extra point at each end, the mirror image of the second point, so every segment has four.
    xs = [2.0 * plane.x(control[0]) - plane.x(control[1])] + [plane.x(p) for p in control]
    ys = [2.0 * plane.y(control[0]) - plane.y(control[1])] + [plane.y(p) for p in control]
    xs.append(2.0 * plane.x(control[n - 1]) - plane.x(control[n - 2]))
    ys.append(2.0 * plane.y(control[n - 1]) - plane.y(control[n - 2]))
    gaps = [knot_gap(xs[k], ys[k], xs[k + 1], ys[k + 1], alpha) for k in range(n + 1)]

    drawn = [(xs[1], ys[1])]
    plane.path(curve, drawn, state=state)
    for seg in range(n - 1):
        a = seg + 1  # the segment runs from xs[a] to xs[a + 1]; xs[a - 1] and xs[a + 2] steer it
        t.set("segment", f"P{seg} to P{seg + 1}")
        plane.mark_all(neighbourhood(control, seg), "frontier")
        plane.mark_all([control[seg], control[seg + 1]], "active")
        mx, my = tangent(xs, ys, gaps, a, gaps[a])
        nx, ny = tangent(xs, ys, gaps, a + 1, gaps[a])
        # A third of each tangent, drawn from its end of the segment: the handles of the same curve as a Bezier.
        plane.path("tangents", [(xs[a] + mx / 3.0, ys[a] + my / 3.0), (xs[a], ys[a])], state="pivot")
        plane.path("arriving tangent", [(xs[a + 1], ys[a + 1]), (xs[a + 1] - nx / 3.0, ys[a + 1] - ny / 3.0)],
                   state="pivot")
        for k in range(1, steps + 1):
            s = k / steps
            x = hermite(xs[a], mx, xs[a + 1], nx, s)
            y = hermite(ys[a], my, ys[a + 1], ny, s)
            drawn.append((x, y))
            plane.extend(curve, x, y)
        plane.mark_all(neighbourhood(control, seg), "idle")
    plane.path("tangents", [])
    plane.path("arriving tangent", [])
    return drawn


def run(input: dict, t: Tracer) -> None:
    t.legend("tree", "Control polygon")
    t.legend("active", "Ends of the segment")
    t.legend("frontier", "Neighbours that set the tangents")
    t.legend("pivot", "Tangent handles")
    plane = t.plane("plane", input["plane"])
    control = [plane.add(float(x), float(y), f"P{i}") for i, (x, y) in enumerate(input["points"])]
    plane.path("control polygon", [(plane.x(p), plane.y(p)) for p in control], state="tree")
    for k, alpha in enumerate(input["alphas"]):
        state = STATES[k % len(STATES)]
        t.legend(state, f"Curve, {name(alpha)}")
        t.set("alpha", alpha)
        t.note(f"The {name(alpha)} spline")
        catmull_rom(plane, t, control, alpha, input["steps"], f"{name(alpha)} curve", state)
