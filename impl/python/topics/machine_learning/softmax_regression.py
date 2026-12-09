"""Softmax regression: one linear score per class, turned into probabilities, trained by gradient descent on cross-entropy."""

from algoviz import TracedGrid, TracedPlane, TracedPlot, Tracer, fmath

# The colour of group k on the plane is the colour of state COLOURS[k], so a region can match its points.
COLOURS = ["tree", "active", "done", "pivot"]


def scores(weights: list[list[float]], x: float, y: float) -> list[float]:
    """Each class's score w_x·x + w_y·y + b at a position."""
    return [w[0] * x + w[1] * y + w[2] for w in weights]


def probabilities(weights: list[list[float]], x: float, y: float) -> list[float]:
    """The softmax of the scores, shifted by the largest score so that no exponential overflows."""
    z = scores(weights, x, y)
    top = max(z)
    p = [fmath.exp(score - top) for score in z]
    total = 0.0
    for value in p:
        total += value
    return [value / total for value in p]


def cross_entropy(weights: list[list[float]], xs: list[float], ys: list[float], labels: list[int]) -> float:
    """The average of -log(probability given to the right class)."""
    total = 0.0
    for i in range(len(xs)):
        z = scores(weights, xs[i], ys[i])
        top = max(z)
        spread = 0.0
        for score in z:
            spread += fmath.exp(score - top)
        # -log softmax, written as log-sum-exp minus the right score, so that it never asks for log(0).
        total += top + fmath.log(spread) - z[labels[i]]
    return total / len(xs)


def predict(weights: list[list[float]], x: float, y: float) -> int:
    """The class with the highest score; the earliest of several equal."""
    z = scores(weights, x, y)
    best = 0
    for k in range(1, len(z)):
        if z[k] > z[best]:
            best = k
    return best


def clip(polygon: list[tuple[float, float]], a: float, b: float, c: float) -> list[tuple[float, float]]:
    """The part of a convex polygon where a·x + b·y + c >= 0 (one step of Sutherland-Hodgman)."""
    kept = []
    for k in range(len(polygon)):
        px, py = polygon[k]
        qx, qy = polygon[(k + 1) % len(polygon)]
        p_side = a * px + b * py + c
        q_side = a * qx + b * qy + c
        if p_side >= 0.0:
            kept.append((px, py))
        if (p_side >= 0.0) != (q_side >= 0.0):
            share = p_side / (p_side - q_side)
            kept.append((px + share * (qx - px), py + share * (qy - py)))
    return kept


def region(plane: TracedPlane, weights: list[list[float]], k: int) -> list[tuple[float, float]]:
    """Where class k scores at least as high as every other class: the plane cut by one line per rival."""
    polygon = [
        (plane.x_min(), plane.y_min()), (plane.x_max(), plane.y_min()),
        (plane.x_max(), plane.y_max()), (plane.x_min(), plane.y_max()),
    ]
    for j in range(len(weights)):
        if j != k and len(polygon) > 0:
            polygon = clip(polygon, weights[k][0] - weights[j][0], weights[k][1] - weights[j][1],
                           weights[k][2] - weights[j][2])
    return polygon if len(polygon) >= 3 else []


def softmax_regression(
    plane: TracedPlane, table: TracedGrid, chart: TracedPlot, t: Tracer, xs: list[float], ys: list[float],
    labels: list[int], classes: int, rate: float, epochs: int, every: int,
) -> list[list[float]]:
    """Start with every score zero and take one step downhill per epoch. Return the weights, one row per class."""
    n = len(xs)
    weights = [[0.0, 0.0, 0.0] for _ in range(classes)]
    for epoch in range(1, epochs + 1):
        chart.add("loss", epoch - 1, cross_entropy(weights, xs, ys, labels))
        # The slope for class k: each point pulls by (probability of k) - (1 if k is its class else 0).
        slopes = [[0.0, 0.0, 0.0] for _ in range(classes)]
        for i in range(n):
            p = probabilities(weights, xs[i], ys[i])
            for k in range(classes):
                error = p[k] - (1.0 if labels[i] == k else 0.0)
                slopes[k][0] += error * xs[i]
                slopes[k][1] += error * ys[i]
                slopes[k][2] += error
        for k in range(classes):
            for m in range(3):
                weights[k][m] -= rate * slopes[k][m] / n

        if epoch % every == 0 or epoch == epochs:
            t.set("epoch", epoch)
            for k in range(classes):
                for m in range(3):
                    table.set_real(k, m, weights[k][m])
                plane.path("class " + str(k + 1), region(plane, weights, k), closed=True, state=COLOURS[k])
            wrong = 0
            for i in range(n):
                if predict(weights, xs[i], ys[i]) != labels[i]:
                    wrong += 1
            t.set("mistakes", wrong)
    chart.add("loss", epochs, cross_entropy(weights, xs, ys, labels))
    return weights


def run(input: dict, t: Tracer) -> None:
    classes = 0
    for _, _, label in input["points"]:
        classes = max(classes, label + 1)
    for k in range(classes):
        t.legend(COLOURS[k], "Class " + str(k + 1))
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
    table = t.table("weights", ["class " + str(k + 1) for k in range(classes)], ["w_x", "w_y", "b"])
    chart = t.plot("loss", ["loss"], "epoch", "cross-entropy")
    softmax_regression(plane, table, chart, t, xs, ys, labels, classes, input["learning_rate"], input["epochs"],
                       input["every"])
