"""De Casteljau's algorithm: a point of a Bezier curve by repeated linear interpolation.

For a parameter t between 0 and 1, replace each pair of neighbouring control points by the
point a fraction t of the way from the first to the second. That leaves one point fewer. Do it
again with the new points, and again, until one point is left: it is the curve's point at t.
"""

from algoviz import TracedPlane, Tracer

LEVELS = ("frontier", "active", "pivot", "visited", "target")  # the colour of each level of the construction
LETTERS = "QRSTUVWXYZ"  # the name of each level's points: Q0, Q1, ... then R0, R1, ...; the last point is B


def lerp(a: float, b: float, t: float) -> float:
    """The number a fraction t of the way from a to b."""
    return (1 - t) * a + t * b


def de_casteljau(plane: TracedPlane, t_value: float, control: list[int]) -> tuple[float, float]:
    """The curve's point at t, drawing the construction: each level of interpolated points and the lines through them."""
    level = control
    made: list[int] = []
    depth = 0
    while len(level) > 1:
        depth += 1
        below = []
        for i in range(len(level) - 1):
            plane.pair(level[i], level[i + 1])
            x = lerp(plane.x(level[i]), plane.x(level[i + 1]), t_value)
            y = lerp(plane.y(level[i]), plane.y(level[i + 1]), t_value)
            if len(level) == 2:
                below.append(plane.add(x, y, "B", "diamond"))
            else:
                below.append(plane.add(x, y, f"{LETTERS[(depth - 1) % len(LETTERS)]}{i}"))
        made.extend(below)
        if len(below) > 1:
            plane.mark_all(below, LEVELS[(depth - 1) % len(LEVELS)])
            plane.path(
                f"level {depth}",
                [(plane.x(p), plane.y(p)) for p in below],
                state=LEVELS[(depth - 1) % len(LEVELS)],
            )
        level = below
    point = level[0]
    plane.mark(point, "path")
    x, y = plane.x(point), plane.y(point)
    # Clear the construction away before the next t.
    plane.remove_all(made)
    for d in range(1, depth):
        plane.path(f"level {d}", [])
    return x, y


def trace_curve(plane: TracedPlane, t: Tracer, control: list[int], steps: int) -> list[tuple[float, float]]:
    """The curve at t = 0, 1/steps, 2/steps, ..., 1."""
    curve = []
    for k in range(steps + 1):
        t_value = k / steps
        t.set("t", t_value)
        x, y = de_casteljau(plane, t_value, control)
        curve.append((x, y))
        if k == 0:
            plane.path("curve", curve, state="done")
        else:
            plane.extend("curve", x, y)
    return curve


def run(input: dict, t: Tracer) -> None:
    t.legend("tree", "Control polygon")
    t.legend("frontier", "Level 1")
    t.legend("active", "Level 2")
    t.legend("pivot", "Level 3")
    t.legend("visited", "Level 4")
    t.legend("path", "Point on the curve")
    t.legend("done", "Curve")
    plane = t.plane("plane", input["plane"])
    control = [plane.add(float(x), float(y), f"P{i}") for i, (x, y) in enumerate(input["points"])]
    plane.path("control polygon", [(plane.x(p), plane.y(p)) for p in control], state="tree")
    trace_curve(plane, t, control, input["steps"])
