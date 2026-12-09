"""Perceptron: learn a straight line that separates two classes by correcting one mistake at a time."""

from algoviz import TracedPlane, TracedPlot, Tracer


def predict(w1: float, w2: float, b: float, x: float, y: float) -> int:
    """Class 1 on the positive side of the line w1·x + w2·y + b = 0, class 0 otherwise."""
    return 1 if w1 * x + w2 * y + b > 0.0 else 0


def boundary(plane: TracedPlane, w1: float, w2: float, b: float) -> list[tuple[float, float]]:
    """Two points on the line w1·x + w2·y + b = 0, on opposite edges of the plane. None if there is no line."""
    if w1 == 0.0 and w2 == 0.0:
        return []
    if abs(w2) >= abs(w1):  # closer to horizontal: one end on the left edge, one on the right
        return [
            (plane.x_min(), -(w1 * plane.x_min() + b) / w2),
            (plane.x_max(), -(w1 * plane.x_max() + b) / w2),
        ]
    return [
        (-(w2 * plane.y_min() + b) / w1, plane.y_min()),
        (-(w2 * plane.y_max() + b) / w1, plane.y_max()),
    ]


def perceptron(
    plane: TracedPlane, chart: TracedPlot, t: Tracer, points: list[int], labels: list[int], max_epochs: int
) -> tuple[float, float, float, bool]:
    """Return the weights w1, w2, b and whether an epoch passed without a mistake."""
    w1 = 0.0
    w2 = 0.0
    b = 0.0
    for epoch in range(1, max_epochs + 1):
        t.set("epoch", epoch)
        mistakes = 0
        for i in range(len(points)):
            plane.probe(points[i])
            x = plane.x(points[i])
            y = plane.y(points[i])
            error = labels[i] - predict(w1, w2, b, x, y)
            if error != 0:
                # The update rule: add the point to the weights if it should be on the
                # positive side, subtract it if it should be on the other.
                mistakes += 1
                plane.mark(points[i], "active")
                w1 += error * x
                w2 += error * y
                b += error
                plane.path("boundary", boundary(plane, w1, w2, b))
                plane.mark(points[i], "idle")
        chart.add("mistakes", epoch, mistakes)
        if mistakes == 0:
            plane.path("boundary", boundary(plane, w1, w2, b), state="path")
            return w1, w2, b, True
    t.note(f"Stopped at the limit of {max_epochs} epochs: the last one still made mistakes")
    return w1, w2, b, False


def run(input: dict, t: Tracer) -> None:
    plane = t.plane("data", input["plane"])
    points = []
    labels = []
    for x, y, label in input["points"]:
        point = plane.add(float(x), float(y))
        plane.group(point, label)
        points.append(point)
        labels.append(label)
    chart = t.plot("mistakes", ["mistakes"], "epoch", "mistakes")
    perceptron(plane, chart, t, points, labels, input["max_epochs"])
