"""Runge-Kutta methods: follow the solution of y′ = f(t, y) in steps of size h, comparing Euler's method with RK4.

Euler's method moves along the slope at the start of each step. The classical fourth-order Runge-Kutta
method (RK4) measures the slope four times, at the start, twice at the middle and at the end, and moves
along a weighted average of them. Halving h divides Euler's error by about 2 and RK4's by about 16.
"""

from algoviz import TracedPlane, TracedPlot, Tracer, fmath


class Equation:
    """y′ = r·y (exponential growth or decay), or y′ = r·y·(1 − y) (logistic growth)."""

    def __init__(self, kind: str, rate: float, t0: float, y0: float) -> None:
        self.kind = kind
        self.rate = rate
        self.t0 = t0
        self.y0 = y0

    def slope(self, t: float, y: float) -> float:
        if self.kind == "logistic":
            return self.rate * y * (1.0 - y)
        return self.rate * y

    def exact(self, t: float) -> float:
        """The true solution through (t0, y0), worked out on paper, for measuring the error."""
        growth = fmath.exp(self.rate * (t - self.t0))
        if self.kind == "logistic":
            return self.y0 * growth / (1.0 - self.y0 + self.y0 * growth)
        return self.y0 * growth


def euler_step(f: Equation, t: float, y: float, h: float) -> float:
    """One step along the slope at the start."""
    return y + h * f.slope(t, y)


def rk4_step(f: Equation, t: float, y: float, h: float, plane: TracedPlane) -> float:
    """One step along a weighted average of four slopes, each drawn as a short line where it was measured."""
    half = h / 2.0
    k1 = f.slope(t, y)
    plane.path("slope k1", slope_mark(t, y, k1, h), state="active")
    k2 = f.slope(t + half, y + half * k1)
    plane.path("slope k2", slope_mark(t + half, y + half * k1, k2, h), state="active")
    k3 = f.slope(t + half, y + half * k2)
    plane.path("slope k3", slope_mark(t + half, y + half * k2, k3, h), state="active")
    k4 = f.slope(t + h, y + h * k3)
    plane.path("slope k4", slope_mark(t + h, y + h * k3, k4, h), state="active")
    return y + h * (k1 + 2.0 * k2 + 2.0 * k3 + k4) / 6.0


def slope_mark(t: float, y: float, slope: float, h: float) -> list[tuple[float, float]]:
    """A short line through (t, y) with the given slope, a quarter of a step to either side."""
    reach = h / 4.0
    return [(t - reach, y - reach * slope), (t + reach, y + reach * slope)]


def log_error(estimate: float, exact: float) -> float:
    """log10 of the error, so that each step down the chart is one more correct digit. Zero counts as 1e-16."""
    return fmath.log(max(abs(estimate - exact), 1e-16)) / fmath.log(10.0)


def solve(f: Equation, h: float, steps: int, plane: TracedPlane, chart: TracedPlot, t: Tracer) -> tuple[float, float]:
    """Take `steps` steps of size h with both methods side by side. Return where each ends."""
    by_euler = f.y0
    by_rk4 = f.y0
    plane.path("Euler path", [(f.t0, by_euler)], state="rejected")
    plane.path("RK4 path", [(f.t0, by_rk4)], state="path")
    for step in range(1, steps + 1):
        start = f.t0 + (step - 1) * h  # from t0 each time, so that rounding does not pile up
        by_euler = euler_step(f, start, by_euler, h)
        plane.extend("Euler path", start + h, by_euler)
        by_rk4 = rk4_step(f, start, by_rk4, h, plane)
        plane.extend("RK4 path", start + h, by_rk4)
        exact = f.exact(f.t0 + step * h)
        t.set("t", f.t0 + step * h)
        t.set("Euler", by_euler)
        t.set("RK4", by_rk4)
        t.set("exact", exact)
        chart.add("Euler", f.t0 + step * h, log_error(by_euler, exact))
        chart.add("RK4", f.t0 + step * h, log_error(by_rk4, exact))
    for name in ("slope k1", "slope k2", "slope k3", "slope k4"):
        plane.path(name, [])
    return by_euler, by_rk4


def run(input: dict, t: Tracer) -> None:
    t.legend("rejected", "Euler")
    t.legend("path", "RK4")
    t.legend("active", "RK4's four slopes")
    f = Equation(input["equation"], float(input["rate"]), float(input["t0"]), float(input["y0"]))
    h = float(input["step"])
    steps = input["steps"]
    plane = t.plane("solution", input["plane"])
    samples = 64
    curve = []
    for k in range(samples + 1):
        time = f.t0 + steps * h * k / samples
        curve.append((time, f.exact(time)))
    plane.path("exact solution", curve)
    chart = t.plot("errors", ["Euler", "RK4"], "t", "log10 error")
    solve(f, h, steps, plane, chart, t)
