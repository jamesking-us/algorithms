"""Gradient descent: walk downhill, each step in proportion to the slope, until the ground is flat."""

import math

from algoviz import TracedPlane, TracedPlot, Tracer

# A bowl is [cx, cy, a, b]: its lowest point and how steeply it rises along x and along y.
Bowl = list[float]


def value(bowl: Bowl, x: float, y: float) -> float:
    """The function to minimise: zero at the bowl's centre and rising in every direction. Lower is better."""
    cx, cy, a, b = bowl
    dx = x - cx
    dy = y - cy
    return a * dx * dx + b * dy * dy


def gradient(bowl: Bowl, x: float, y: float) -> tuple[float, float]:
    """The slope at a position: how fast the value rises along x and along y. It points uphill."""
    cx, cy, a, b = bowl
    return 2.0 * a * (x - cx), 2.0 * b * (y - cy)


def gradient_descent(
    plane: TracedPlane, chart: TracedPlot, t: Tracer, bowl: Bowl, start: tuple[float, float],
    rate: float, tolerance: float, max_steps: int,
) -> tuple[float, float]:
    """Step downhill from the start until the slope is below the tolerance or the steps run out."""
    x, y = start
    guess = plane.add(x, y, label="guess")
    plane.path("trail", [(x, y)])
    chart.add("value", 0, value(bowl, x, y))

    for step in range(1, max_steps + 1):
        t.set("step", step)
        plane.probe(guess)
        gx, gy = gradient(bowl, x, y)
        slope = math.sqrt(gx * gx + gy * gy)
        t.set("slope", slope)
        if slope < tolerance:
            plane.mark(guess, "done")
            return x, y

        # Step against the gradient: downhill, and further where the ground is steeper.
        x = x - rate * gx
        y = y - rate * gy
        # A step that would leave the map stops at its edge.
        x = min(max(x, plane.x_min()), plane.x_max())
        y = min(max(y, plane.y_min()), plane.y_max())
        plane.move(guess, x, y)
        plane.extend("trail", x, y)
        chart.add("value", step, value(bowl, x, y))

    t.note("Out of steps, and the ground here is still not flat")
    return x, y


def run(input: dict, t: Tracer) -> None:
    bowl = input["bowl"]
    plane = t.plane("landscape", input["plane"])
    plane.set_field(33, 33, lambda x, y: value(bowl, x, y), relief=True)
    t.note("On this landscape lower is better: the aim is the bottom of the bowl")
    chart = t.plot("value", ["value"], "step", "value")
    gradient_descent(
        plane, chart, t, bowl, (input["start"][0], input["start"][1]), input["rate"], input["tolerance"],
        input["max_steps"],
    )
