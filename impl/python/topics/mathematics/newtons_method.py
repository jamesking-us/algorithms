"""Newton's method: find where a curve crosses zero by following its tangent line, again and again."""

from algoviz import TracedPlane, TracedPlot, Tracer


def value(coefficients: list[float], x: float) -> float:
    """The polynomial at x, by Horner's rule. coefficients[k] multiplies x to the power k."""
    total = 0.0
    for k in range(len(coefficients) - 1, -1, -1):
        total = total * x + coefficients[k]
    return total


def slope(coefficients: list[float], x: float) -> float:
    """The derivative of the polynomial at x: the slope of its tangent line there."""
    total = 0.0
    for k in range(len(coefficients) - 1, 0, -1):
        total = total * x + k * coefficients[k]
    return total


def newton(
    coefficients: list[float], x: float, tolerance: float, max_steps: int,
    plane: TracedPlane, chart: TracedPlot, t: Tracer,
) -> float | None:
    """Return an x where the polynomial is within tolerance of zero, or None if the method does not get there."""
    for step in range(max_steps + 1):
        y = value(coefficients, x)
        point = plane.add(x, y, label=f"x{step}")
        chart.add("estimate", step, x)
        t.set("x", x)
        t.set("f(x)", y)
        if abs(y) <= tolerance:
            plane.mark(point, "path")
            return x
        if step == max_steps:
            break
        m = slope(coefficients, x)
        if m == 0.0:
            t.note("The tangent here is flat. It never meets the axis, so there is no next estimate.")
            plane.mark(point, "rejected")
            return None
        next_x = x - y / m  # where the tangent line at (x, y) crosses the axis
        plane.path("tangent", [(x, y), (next_x, 0.0)], state="active")
        x = next_x
    t.note(f"Still not at a root after {max_steps} steps: give up")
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
    chart = t.plot("estimates", ["estimate"], "step", "x")
    newton(coefficients, float(input["start"]), input["tolerance"], input["max_steps"], plane, chart, t)
