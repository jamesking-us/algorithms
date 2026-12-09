"""Bisection method: trap a root between two points where the function has opposite signs, then halve the gap."""

from algoviz import TracedPlane, TracedPlot, Tracer, fmath


def value(coefficients: list[float], x: float) -> float:
    """The polynomial at x, by Horner's rule. coefficients[k] multiplies x to the power k."""
    total = 0.0
    for k in range(len(coefficients) - 1, -1, -1):
        total = total * x + coefficients[k]
    return total


def same_sign(p: float, q: float) -> bool:
    """Whether two nonzero numbers are both negative or both positive. Comparing signs, unlike p * q > 0, cannot underflow."""
    return (p < 0.0) == (q < 0.0)


def bisect(
    coefficients: list[float], a: float, b: float, tolerance: float, max_steps: int,
    plane: TracedPlane, chart: TracedPlot, t: Tracer,
) -> float | None:
    """Return an x within tolerance of a root in [a, b], or None if f(a) and f(b) have the same sign."""
    fa = value(coefficients, a)
    fb = value(coefficients, b)
    left = plane.add(a, fa, label="a")
    right = plane.add(b, fb, label="b")
    plane.path("bracket", [(a, 0.0), (b, 0.0)], state="frontier")
    if fa == 0.0:
        plane.mark(left, "path")
        return a
    if fb == 0.0:
        plane.mark(right, "path")
        return b
    if same_sign(fa, fb):
        plane.mark_all([left, right], "rejected")
        t.note("f(a) and f(b) have the same sign, so nothing says a root lies between them: bisection cannot start")
        return None

    middle = -1
    for step in range(1, max_steps + 1):
        m = a + (b - a) / 2
        fm = value(coefficients, m)
        if middle < 0:
            middle = plane.add(m, fm, label="m", shape="diamond")
        else:
            plane.move(middle, m, fm)
        plane.probe(middle)
        error = (b - a) / 2  # the root lies in [a, b], so it is at most this far from m
        chart.add("error bound", step, fmath.log(error) / fmath.log(10.0))
        t.set("m", m)
        t.set("f(m)", fm)
        t.set("error bound", error)
        if fm == 0.0 or error <= tolerance:
            plane.mark(middle, "path")
            return m
        # The sign test: the root is in whichever half still has a change of sign.
        if same_sign(fa, fm):
            plane.path("dropped half", [(a, 0.0), (m, 0.0)], state="rejected")
            a, fa = m, fm
            plane.move(left, a, fa)
        else:
            plane.path("dropped half", [(m, 0.0), (b, 0.0)], state="rejected")
            b, fb = m, fm
            plane.move(right, b, fb)
        plane.path("bracket", [(a, 0.0), (b, 0.0)], state="frontier")
    t.note(f"Out of steps after {max_steps} halvings: the root is somewhere in the bracket")
    return a + (b - a) / 2


def run(input: dict, t: Tracer) -> None:
    coefficients = [float(c) for c in input["coefficients"]]
    t.legend("frontier", "Bracket")
    plane = t.plane("curve", input["plane"])
    samples = 48
    curve = []
    for k in range(samples + 1):
        x = plane.x_min() + (plane.x_max() - plane.x_min()) * k / samples
        curve.append((x, value(coefficients, x)))
    plane.path("curve", curve)
    plane.path("axis", [(plane.x_min(), 0.0), (plane.x_max(), 0.0)])
    chart = t.plot("error", ["error bound"], "step", "log10 error bound")
    bisect(coefficients, float(input["a"]), float(input["b"]), input["tolerance"], input["max_steps"], plane, chart, t)
