"""Monte Carlo estimation: estimate pi by throwing random points at a square and counting how many land inside a quarter circle."""

from algoviz import Prng, TracedPlane, TracedPlot, Tracer, fmath


def quarter_circle(segments: int) -> list[tuple[float, float]]:
    """Points along the arc of radius 1 from (1, 0) to (0, 1), for drawing it."""
    arc = []
    for k in range(segments + 1):
        angle = fmath.PI / 2 * k / segments
        arc.append((fmath.cos(angle), fmath.sin(angle)))
    return arc


def estimate_pi(plane: TracedPlane, chart: TracedPlot, t: Tracer, count: int, prng: Prng) -> float:
    """Return an estimate of pi from `count` random points in the unit square.

    The quarter circle covers pi/4 of the square, so that is the share of points expected inside it."""
    inside = 0
    estimate = 0.0
    for thrown in range(1, count + 1):
        x = prng.next_double()
        y = prng.next_double()
        point = plane.add(x, y)
        if x * x + y * y <= 1.0:
            inside += 1
            plane.group(point, 0)
        else:
            plane.group(point, 1)
        estimate = 4.0 * inside / thrown
        chart.add("estimate", thrown, estimate)
    t.set("points", count)
    t.set("inside", inside)
    t.set("estimate", estimate)
    return estimate


def run(input: dict, t: Tracer) -> None:
    plane = t.plane("square", input["plane"])
    plane.path("quarter circle", quarter_circle(32))
    chart = t.plot("running estimate", ["estimate", "pi"], "points", "estimate")
    chart.add("pi", 0, fmath.PI)  # the true value, drawn as a level line to compare against
    chart.add("pi", input["points"], fmath.PI)
    estimate_pi(plane, chart, t, input["points"], Prng(input["seed"]))
