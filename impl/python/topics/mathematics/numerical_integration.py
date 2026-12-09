"""Trapezoid and Simpson's rules: estimate the area under a curve from its values at equally spaced points.

The trapezoid rule joins neighbouring points with straight lines. Simpson's rule puts a parabola through
each pair of panels. Halving the panels keeps every point already used, so only the new midpoints cost
an evaluation.
"""

from algoviz import TracedGrid, TracedPlane, TracedPlot, Tracer, fmath


class Function:
    """sin x, or a polynomial whose coefficients[k] multiplies x to the power k."""

    def __init__(self, kind: str, coefficients: list[float]) -> None:
        self.kind = kind
        self.coefficients = coefficients

    def at(self, x: float) -> float:
        if self.kind == "sine":
            return fmath.sin(x)
        total = 0.0
        for k in range(len(self.coefficients) - 1, -1, -1):
            total = total * x + self.coefficients[k]
        return total

    def exact_integral(self, a: float, b: float) -> float:
        """The area from a to b worked out on paper: from the antiderivative, -cos x or the polynomial's."""
        if self.kind == "sine":
            return fmath.cos(a) - fmath.cos(b)
        return self.antiderivative(b) - self.antiderivative(a)

    def antiderivative(self, x: float) -> float:
        total = 0.0
        for k in range(len(self.coefficients) - 1, -1, -1):
            total = total * x + self.coefficients[k] / (k + 1)
        return total * x


def trapezoid(ys: list[float], h: float) -> float:
    """h times (half the first value, every value in between, half the last)."""
    total = (ys[0] + ys[-1]) / 2
    for i in range(1, len(ys) - 1):
        total += ys[i]
    return total * h


def simpson(ys: list[float], h: float) -> float:
    """h/3 times the values weighted 1, 4, 2, 4, ..., 2, 4, 1. Needs an even number of panels."""
    total = ys[0] + ys[-1]
    for i in range(1, len(ys) - 1):
        total += (4.0 if i % 2 == 1 else 2.0) * ys[i]
    return total * h / 3


def log_error(estimate: float, exact: float) -> float:
    """log10 of the error, so that each step down the chart is one more correct digit. Zero counts as 1e-16."""
    return fmath.log(max(abs(estimate - exact), 1e-16)) / fmath.log(10.0)


def trapezoid_outline(xs: list[float], ys: list[float]) -> list[tuple[float, float]]:
    """The panels as one closed line: up each side, along each straight top, and back along the axis."""
    outline = [(xs[0], 0.0), (xs[0], ys[0])]
    for i in range(1, len(xs)):
        outline.append((xs[i], ys[i]))
        outline.append((xs[i], 0.0))
        if i < len(xs) - 1:
            outline.append((xs[i], ys[i]))
    return outline


def simpson_outline(xs: list[float], ys: list[float], h: float) -> list[tuple[float, float]]:
    """Each pair of panels topped by the parabola through its three points, drawn as eight short pieces."""
    outline = [(xs[0], 0.0), (xs[0], ys[0])]
    for i in range(0, len(xs) - 2, 2):
        y0, y1, y2 = ys[i], ys[i + 1], ys[i + 2]
        for k in range(1, 9):
            s = k / 4  # how far along the pair, in panels: 0 at its left end, 2 at its right
            y = y0 * (s - 1) * (s - 2) / 2 - y1 * s * (s - 2) + y2 * s * (s - 1) / 2
            outline.append((xs[i] + s * h, y))
        outline.append((xs[i + 2], 0.0))
        if i + 2 < len(xs) - 1:
            outline.append((xs[i + 2], ys[i + 2]))
    return outline


def integrate(
    f: Function, a: float, b: float, max_panels: int,
    plane: TracedPlane, table: TracedGrid, chart: TracedPlot, t: Tracer,
) -> tuple[float, float]:
    """Return the trapezoid and Simpson estimates with max_panels panels, after showing every halving on the way."""
    exact = f.exact_integral(a, b)
    t.set("exact area", exact)
    xs = [a, b]
    ys = [f.at(a), f.at(b)]
    plane.add(a, ys[0])
    plane.add(b, ys[1])
    panels = 1
    column = 0
    estimates = (0.0, 0.0)
    while panels < max_panels:
        panels *= 2
        h = (b - a) / panels
        # Keep the old points and evaluate f only at the midpoints between them.
        new_xs = [a]
        new_ys = [ys[0]]
        for i in range(1, panels + 1):
            if i % 2 == 0:
                new_xs.append(xs[i // 2])
                new_ys.append(ys[i // 2])
            else:
                x = a + i * h
                y = f.at(x)
                point = plane.add(x, y)
                plane.probe(point)
                new_xs.append(x)
                new_ys.append(y)
        xs, ys = new_xs, new_ys
        t.set("panels", panels)
        t.set("evaluations of f", panels + 1)
        by_trapezoid = trapezoid(ys, h)
        plane.path("parabolas", [])
        plane.path("trapezoids", trapezoid_outline(xs, ys), closed=True, state="frontier")
        table.set_real(0, column, by_trapezoid)
        table.set_real(1, column, abs(by_trapezoid - exact))
        chart.add("trapezoid", panels, log_error(by_trapezoid, exact))
        by_simpson = simpson(ys, h)
        plane.path("parabolas", simpson_outline(xs, ys, h), closed=True, state="path")
        table.set_real(2, column, by_simpson)
        table.set_real(3, column, abs(by_simpson - exact))
        chart.add("Simpson", panels, log_error(by_simpson, exact))
        estimates = (by_trapezoid, by_simpson)
        column += 1
    return estimates


def run(input: dict, t: Tracer) -> None:
    t.legend("frontier", "Trapezoids")
    t.legend("path", "Simpson's parabolas")
    f = Function(input["function"], [float(c) for c in input.get("coefficients", [])])
    a = float(input["a"])
    b = float(input["b"])
    max_panels = input["max_panels"]
    plane = t.plane("curve", input["plane"])
    samples = 64
    curve = []
    for k in range(samples + 1):
        x = plane.x_min() + (plane.x_max() - plane.x_min()) * k / samples
        curve.append((x, f.at(x)))
    plane.path("curve", curve)
    plane.path("axis", [(plane.x_min(), 0.0), (plane.x_max(), 0.0)])
    columns = []
    panels = 2
    while panels <= max_panels:
        columns.append(str(panels))
        panels *= 2
    table = t.table("estimates", ["trapezoid", "trapezoid error", "Simpson", "Simpson error"], columns)
    chart = t.plot("errors", ["trapezoid", "Simpson"], "panels", "log10 error")
    integrate(f, a, b, max_panels, plane, table, chart, t)
