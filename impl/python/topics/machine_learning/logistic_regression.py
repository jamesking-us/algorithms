"""Logistic regression: learn a line between two classes, and how sure to be, by gradient descent on log loss."""

from algoviz import TracedPlane, TracedPlot, Tracer, fmath


def log_loss(xs: list[float], ys: list[float], labels: list[int], w1: float, w2: float, b: float) -> float:
    """The average of -log(probability the model gave to the right class)."""
    total = 0.0
    for i in range(len(xs)):
        z = w1 * xs[i] + w2 * ys[i] + b
        margin = z if labels[i] == 1 else -z
        # -log(sigmoid(margin)), written so that a confident wrong answer cannot ask for log(0).
        total += fmath.log(1.0 + fmath.exp(-margin))
    return total / len(xs)


def mistakes(xs: list[float], ys: list[float], labels: list[int], w1: float, w2: float, b: float) -> int:
    """How many points are on the wrong side of the line where the probability is one half."""
    wrong = 0
    for i in range(len(xs)):
        predicted = 1 if w1 * xs[i] + w2 * ys[i] + b > 0.0 else 0
        if predicted != labels[i]:
            wrong += 1
    return wrong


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


def logistic_regression(
    plane: TracedPlane, chart: TracedPlot, t: Tracer, xs: list[float], ys: list[float], labels: list[int],
    rate: float, epochs: int,
) -> tuple[float, float, float]:
    """Start with no line and take one step downhill on the loss per epoch. Return w1, w2 and b."""
    w1 = 0.0
    w2 = 0.0
    b = 0.0
    wrong = mistakes(xs, ys, labels, w1, w2, b)
    t.set("mistakes", wrong)
    chart.add("loss", 0, log_loss(xs, ys, labels, w1, w2, b))
    for epoch in range(1, epochs + 1):
        # The slope of the loss: each point pulls in proportion to how wrong its probability is.
        slope1 = 0.0
        slope2 = 0.0
        slope_b = 0.0
        for i in range(len(xs)):
            error = fmath.sigmoid(w1 * xs[i] + w2 * ys[i] + b) - labels[i]
            slope1 += error * xs[i]
            slope2 += error * ys[i]
            slope_b += error
        w1 -= rate * slope1 / len(xs)
        w2 -= rate * slope2 / len(xs)
        b -= rate * slope_b / len(xs)
        plane.path("boundary", boundary(plane, w1, w2, b))
        still_wrong = mistakes(xs, ys, labels, w1, w2, b)
        if still_wrong != wrong:
            wrong = still_wrong
            t.set("mistakes", wrong)
        chart.add("loss", epoch, log_loss(xs, ys, labels, w1, w2, b))
    return w1, w2, b


def run(input: dict, t: Tracer) -> None:
    plane = t.plane("data", input["plane"])
    xs = []
    ys = []
    labels = []
    for x, y, label in input["points"]:
        point = plane.add(float(x), float(y))
        plane.group(point, label)
        xs.append(float(x))
        ys.append(float(y))
        labels.append(label)
    chart = t.plot("loss", ["loss"], "epoch", "log loss")
    logistic_regression(plane, chart, t, xs, ys, labels, input["learning_rate"], input["epochs"])
