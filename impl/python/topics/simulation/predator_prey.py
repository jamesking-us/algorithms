"""The Lotka-Volterra equations: prey that breed and predators that eat them, integrated with RK4.

With x prey and y predators, x' = alpha * x - beta * x * y (prey breed and are eaten) and
y' = delta * x * y - gamma * y (predators grow by eating and die off). Neither population settles: plenty of prey
feeds the predators, the predators eat the prey down, then starve, and the prey recover. In the phase plane of
(x, y) every solution is a closed orbit round the equilibrium (gamma / delta, alpha / beta), because the quantity
V = delta * x - gamma * ln x + beta * y - alpha * ln y never changes. Each step of the classical fourth-order
Runge-Kutta method (RK4) samples the slope four times; Euler's method, shown for comparison, samples it once and
spirals outwards.
"""

from algoviz import TracedPlane, TracedPlot, Tracer, fmath


class Model:
    """The four rates of the Lotka-Volterra equations."""

    def __init__(self, alpha: float, beta: float, gamma: float, delta: float) -> None:
        self.alpha = alpha
        self.beta = beta
        self.gamma = gamma
        self.delta = delta

    def slope(self, x: float, y: float) -> tuple[float, float]:
        """(x', y'): how fast prey and predators change."""
        return self.alpha * x - self.beta * x * y, self.delta * x * y - self.gamma * y

    def conserved(self, x: float, y: float) -> float:
        """V = delta * x - gamma * ln x + beta * y - alpha * ln y, the same all along an exact orbit."""
        return self.delta * x - self.gamma * fmath.log(x) + self.beta * y - self.alpha * fmath.log(y)


def rk4_step(f: Model, x: float, y: float, h: float) -> tuple[float, float]:
    """One step along a weighted average of the slopes at the start, twice at the middle and at the end."""
    kx1, ky1 = f.slope(x, y)
    kx2, ky2 = f.slope(x + h / 2.0 * kx1, y + h / 2.0 * ky1)
    kx3, ky3 = f.slope(x + h / 2.0 * kx2, y + h / 2.0 * ky2)
    kx4, ky4 = f.slope(x + h * kx3, y + h * ky3)
    return x + h / 6.0 * (kx1 + 2.0 * kx2 + 2.0 * kx3 + kx4), y + h / 6.0 * (ky1 + 2.0 * ky2 + 2.0 * ky3 + ky4)


def show_conserved(t: Tracer, name: str, f: Model, x: float, y: float) -> None:
    """Show V, which is only defined while both populations are positive."""
    if x > 0.0 and y > 0.0:
        t.set(name, f.conserved(x, y))


def euler_step(f: Model, x: float, y: float, h: float) -> tuple[float, float]:
    """One step along the slope at the start."""
    kx, ky = f.slope(x, y)
    return x + h * kx, y + h * ky


def simulate(f: Model, x: float, y: float, h: float, steps: int, euler: bool, plane: TracedPlane, chart: TracedPlot,
             t: Tracer) -> tuple[float, float]:
    """Take `steps` steps of size h from (x, y), drawing the populations over time and the orbit in the phase plane.
    With `euler`, also follow Euler's method from the same start. Returns where RK4 ends."""
    now = plane.add(x, y, "now")
    plane.path("RK4 orbit", [(x, y)], state="path")
    chart.add("prey", 0, x)
    chart.add("predators", 0, y)
    show_conserved(t, "V (RK4)", f, x, y)
    ex, ey = x, y
    if euler:
        plane.path("Euler orbit", [(ex, ey)], state="pivot")
    for step in range(1, steps + 1):
        x, y = rk4_step(f, x, y, h)
        plane.extend("RK4 orbit", x, y)
        plane.move(now, x, y)
        chart.add("prey", step * h, x)
        chart.add("predators", step * h, y)
        show_conserved(t, "V (RK4)", f, x, y)
        if euler:
            ex, ey = euler_step(f, ex, ey, h)
            plane.extend("Euler orbit", ex, ey)
            show_conserved(t, "V (Euler)", f, ex, ey)
    return x, y


def run(input: dict, t: Tracer) -> None:
    t.legend("path", "RK4 orbit")
    t.legend("pivot", "Euler orbit")
    f = Model(input["alpha"], input["beta"], input["gamma"], input["delta"])
    plane = t.plane("phase plane", input["plane"])
    plane.add(f.gamma / f.delta, f.alpha / f.beta, "equilibrium", "diamond")
    chart = t.plot("populations", ["prey", "predators"], "time", "population")
    t.set("h", input["step"])
    simulate(f, input["prey"], input["predators"], input["step"], input["steps"], input["euler"], plane, chart, t)
