"""Momentum and Adam: gradient descent that remembers its earlier steps, raced against the plain kind."""

import math

from algoviz import TracedPlane, TracedPlot, Tracer

# A surface is [cx, cy, a, b, q]. With dx and dy measured from (cx, cy),
# f = a·dx² + b·dy² + q·dy⁴. Positive a and b make a bowl. A negative b with a positive q
# makes a saddle: a ridge along dy = 0 with a trough on either side of it.
Surface = list[float]

# The trail of each method is drawn in the colour its line has on the chart.
TRAIL_COLOURS = ["tree", "active", "done"]


def value(surface: Surface, x: float, y: float) -> float:
    """The function to minimise. Lower is better."""
    cx, cy, a, b, q = surface
    dx = x - cx
    dy = y - cy
    return a * dx * dx + b * dy * dy + q * dy * dy * dy * dy


def gradient(surface: Surface, x: float, y: float) -> tuple[float, float]:
    """The slope at a position: how fast the value rises along x and along y. It points uphill."""
    cx, cy, a, b, q = surface
    dx = x - cx
    dy = y - cy
    return 2.0 * a * dx, 2.0 * b * dy + 4.0 * q * dy * dy * dy


class Plain:
    """Plain gradient descent: every step is the rate times the gradient, downhill."""

    def __init__(self, rate: float) -> None:
        self.rate = rate

    def step(self, gx: float, gy: float) -> tuple[float, float]:
        return -self.rate * gx, -self.rate * gy


class Momentum:
    """Gradient descent with a velocity: each step keeps a fraction of the step before it."""

    def __init__(self, rate: float, keep: float) -> None:
        self.rate = rate
        self.keep = keep
        self.vx = 0.0
        self.vy = 0.0

    def step(self, gx: float, gy: float) -> tuple[float, float]:
        # Slopes that keep their sign add up; slopes that keep changing sign cancel.
        self.vx = self.keep * self.vx - self.rate * gx
        self.vy = self.keep * self.vy - self.rate * gy
        return self.vx, self.vy


class Adam:
    """Adam: for each coordinate, a running mean of the slope divided by its typical size."""

    def __init__(self, rate: float, beta1: float, beta2: float, epsilon: float) -> None:
        self.rate = rate
        self.beta1 = beta1
        self.beta2 = beta2
        self.epsilon = epsilon
        self.mean = [0.0, 0.0]  # running mean of each slope
        self.square = [0.0, 0.0]  # running mean of each slope squared
        self.weight1 = 1.0  # beta1 to the power of the number of steps taken
        self.weight2 = 1.0  # beta2 to the same power

    def step(self, gx: float, gy: float) -> tuple[float, float]:
        self.weight1 *= self.beta1
        self.weight2 *= self.beta2
        move = [0.0, 0.0]
        for k, slope in enumerate((gx, gy)):
            self.mean[k] = self.beta1 * self.mean[k] + (1.0 - self.beta1) * slope
            self.square[k] = self.beta2 * self.square[k] + (1.0 - self.beta2) * slope * slope
            # Both means start at zero, which drags them low at first. Dividing by one
            # minus the weight undoes exactly that.
            mean = self.mean[k] / (1.0 - self.weight1)
            square = self.square[k] / (1.0 - self.weight2)
            move[k] = -self.rate * mean / (math.sqrt(square) + self.epsilon)
        return move[0], move[1]


def race(
    plane: TracedPlane, chart: TracedPlot, t: Tracer, surface: Surface, start: tuple[float, float],
    names: list[str], methods: list, tolerance: float, max_steps: int,
) -> list[tuple[float, float]]:
    """Run every method from the same start, one step each in turn. Return where each one ends.

    A method has settled, and takes no more steps, once the slope where it stands is below the tolerance.
    """
    count = len(methods)
    xs = [start[0]] * count
    ys = [start[1]] * count
    settled = [False] * count
    points = []
    for k in range(count):
        point = plane.add(xs[k], ys[k], label=names[k])
        plane.group(point, k)
        plane.path(names[k] + " trail", [(xs[k], ys[k])], state=TRAIL_COLOURS[k % 3])
        chart.add(names[k], 0, value(surface, xs[k], ys[k]))
        points.append(point)

    running = count
    for step in range(1, max_steps + 1):
        if running == 0:
            break
        t.set("step", step)
        for k in range(count):
            if settled[k]:
                continue
            gx, gy = gradient(surface, xs[k], ys[k])
            if math.sqrt(gx * gx + gy * gy) < tolerance:
                settled[k] = True
                running -= 1
                t.set(names[k] + " settled after", step - 1)
                continue

            dx, dy = methods[k].step(gx, gy)
            # A step that would leave the map stops at its edge.
            xs[k] = min(max(xs[k] + dx, plane.x_min()), plane.x_max())
            ys[k] = min(max(ys[k] + dy, plane.y_min()), plane.y_max())
            plane.move(points[k], xs[k], ys[k])
            plane.extend(names[k] + " trail", xs[k], ys[k])
            chart.add(names[k], step, value(surface, xs[k], ys[k]))

    return list(zip(xs, ys))


def run(input: dict, t: Tracer) -> None:
    surface = input["surface"]
    plane = t.plane("landscape", input["plane"])
    plane.set_field(33, 33, lambda x, y: value(surface, x, y))
    t.note("Lower is better: all three methods start together and look for the lowest ground")
    names = ["plain", "momentum", "Adam"]
    chart = t.plot("value", names, "step", "value")
    methods = [
        Plain(input["rate"]),
        Momentum(input["rate"], input["momentum"]),
        Adam(input["adam_rate"], input["beta1"], input["beta2"], input["epsilon"]),
    ]
    race(
        plane, chart, t, surface, (input["start"][0], input["start"][1]), names, methods,
        input["tolerance"], input["max_steps"],
    )
