"""Secant method: find a root by following the line through the last two estimates to where it crosses zero."""

from algoviz import TracedPlane, TracedPlot, Tracer, fmath


def value(coefficients: list[float], x: float) -> float:
    """The polynomial at x, by Horner's rule. coefficients[k] multiplies x to the power k."""
    total = 0.0
    for k in range(len(coefficients) - 1, -1, -1):
        total = total * x + coefficients[k]
    return total


def digits(y: float) -> float:
    """log10 |y|, the size of f(x) as a power of ten: -6 means f(x) is about 0.000001. Zero counts as 1e-16."""
    return fmath.log(max(abs(y), 1e-16)) / fmath.log(10.0)


def secant(
    coefficients: list[float], x0: float, x1: float, tolerance: float, max_steps: int,
    plane: TracedPlane, chart: TracedPlot, t: Tracer,
) -> float | None:
    """Return an x where the polynomial is within tolerance of zero, or None if the method does not get there."""
    f0 = value(coefficients, x0)
    f1 = value(coefficients, x1)
    older = plane.add(x0, f0, label="x0")
    newer = plane.add(x1, f1, label="x1")
    chart.add("secant", 1, digits(f0))
    chart.add("secant", 2, digits(f1))
    for step in range(2, max_steps + 2):
        if abs(f1) <= tolerance:
            plane.mark(newer, "path")
            return x1
        if f1 == f0:
            t.note("The last two points are level: the line through them never meets the axis")
            plane.mark_all([older, newer], "rejected")
            return None
        x2 = x1 - f1 * (x1 - x0) / (f1 - f0)  # where the line through (x0, f0) and (x1, f1) crosses the axis
        if abs(x2) > 1e6:
            t.note("The line through the last two points is nearly level and sends the next estimate far away: give up")
            return None
        plane.path("secant", [(x0, f0), (x1, f1), (x2, 0.0)], state="active")
        f2 = value(coefficients, x2)
        plane.mark(older, "visited")
        older, newer = newer, plane.add(x2, f2, label=f"x{step}")
        chart.add("secant", step + 1, digits(f2))
        t.set("x", x2)
        t.set("f(x)", f2)
        x0, f0, x1, f1 = x1, f1, x2, f2
    if abs(f1) <= tolerance:
        plane.mark(newer, "path")
        return x1
    t.note(f"Still not at a root after {max_steps} steps: give up")
    return None


def bisection(coefficients: list[float], a: float, b: float, tolerance: float, max_steps: int, chart: TracedPlot) -> float | None:
    """Bisection on the same function, for comparison: only how close each midpoint is to a root is drawn."""
    fa = value(coefficients, a)
    fb = value(coefficients, b)
    chart.add("bisection", 1, digits(fa))
    chart.add("bisection", 2, digits(fb))
    for step in range(1, max_steps + 1):
        m = a + (b - a) / 2
        fm = value(coefficients, m)
        chart.add("bisection", step + 2, digits(fm))
        if abs(fm) <= tolerance:
            return m
        if (fa < 0.0) == (fm < 0.0):
            a, fa = m, fm
        else:
            b, fb = m, fm
    return None


def run(input: dict, t: Tracer) -> None:
    coefficients = [float(c) for c in input["coefficients"]]
    plane = t.plane("curve", input["plane"])
    samples = 48
    curve = []
    for k in range(samples + 1):
        x = plane.x_min() + (plane.x_max() - plane.x_min()) * k / samples
        curve.append((x, value(coefficients, x)))
    plane.path("curve", curve)
    plane.path("axis", [(plane.x_min(), 0.0), (plane.x_max(), 0.0)])
    chart = t.plot("accuracy", ["secant", "bisection"], "evaluations of f", "log10 |f(x)|")
    x0 = float(input["x0"])
    x1 = float(input["x1"])
    secant(coefficients, x0, x1, input["tolerance"], input["max_steps"], plane, chart, t)
    f0 = value(coefficients, x0)
    f1 = value(coefficients, x1)
    if f0 != 0.0 and f1 != 0.0 and (f0 < 0.0) != (f1 < 0.0):
        t.note("For comparison, bisection on the same function, starting from the same two points")
        bisection(coefficients, x0, x1, input["tolerance"], input["bisection_steps"], chart)
    else:
        t.note("f has the same sign at both starting points, so bisection could not even start from them")
