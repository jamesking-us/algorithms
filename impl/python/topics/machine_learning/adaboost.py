"""AdaBoost: train one-question classifiers in turn, each on the points the ones before it got wrong, and let them vote."""

import math
from dataclasses import dataclass

from algoviz import TracedGrid, TracedPlane, TracedPlot, Tracer, fmath

AXES = ["x", "y"]


@dataclass
class Stump:
    """Predicts `sign` (+1 or -1) where the coordinate on `axis` is below the threshold, and the opposite elsewhere."""

    axis: int
    threshold: float
    sign: int

    def predict(self, x: float, y: float) -> int:
        value = x if self.axis == 0 else y
        return self.sign if value < self.threshold else -self.sign


def decimal(value: float) -> str:
    """The number to two decimal places without trailing zeros, written the same way in every language."""
    hundredths = math.floor(abs(value) * 100.0 + 0.5)
    text = str(hundredths // 100)
    if hundredths % 100 != 0:
        text += "." + str(hundredths % 100 // 10)
        if hundredths % 10 != 0:
            text += str(hundredths % 10)
    return "-" + text if value < 0.0 and hundredths > 0 else text


def describe(stump: Stump) -> str:
    """The stump as a rule, such as "x < 3.5 is +"."""
    return AXES[stump.axis] + " < " + decimal(stump.threshold) + " is " + ("+" if stump.sign > 0 else "-")


def best_stump(xs: list[float], ys: list[float], labels: list[int], weights: list[float]) -> tuple[Stump | None, float]:
    """The stump with the smallest weighted error, and that error. None if every point is in the same place.

    Thresholds lie halfway between neighbouring values on each axis; each is tried both ways
    round. Of equally good stumps the first one tried wins.
    """
    best = None
    best_error = 0.0
    for axis in range(2):
        coordinates = xs if axis == 0 else ys
        values = sorted(set(coordinates))
        for k in range(len(values) - 1):
            threshold = (values[k] + values[k + 1]) / 2.0
            for sign in (1, -1):
                stump = Stump(axis, threshold, sign)
                error = 0.0
                for i in range(len(xs)):
                    if stump.predict(xs[i], ys[i]) != labels[i]:
                        error += weights[i]
                if best is None or error < best_error:
                    best = stump
                    best_error = error
    return best, best_error


def score(stumps: list[Stump], alphas: list[float], x: float, y: float) -> float:
    """The weighted vote at a position: positive means class +, negative class -."""
    total = 0.0
    for k in range(len(stumps)):
        total += alphas[k] * stumps[k].predict(x, y)
    return total


def boundary(plane: TracedPlane, stump: Stump) -> list[tuple[float, float]]:
    if stump.axis == 0:
        return [(stump.threshold, plane.y_min()), (stump.threshold, plane.y_max())]
    return [(plane.x_min(), stump.threshold), (plane.x_max(), stump.threshold)]


def adaboost(
    plane: TracedPlane, table: TracedGrid, chart: TracedPlot, t: Tracer, points: list[int], labels: list[int],
    rounds: int,
) -> tuple[list[Stump], list[float]]:
    """Boost stumps for up to `rounds` rounds. Return the stumps and their votes."""
    n = len(points)
    xs = [plane.x(p) for p in points]
    ys = [plane.y(p) for p in points]
    weights = [1.0 / n] * n
    for i in range(n):
        table.set_real(0, i, weights[i])
    stumps: list[Stump] = []
    alphas: list[float] = []
    for round in range(1, rounds + 1):
        t.set("round", round)
        stump, error = best_stump(xs, ys, labels, weights)
        if stump is None:
            t.note("Every point is in the same place, so no stump can split them")
            break
        t.set("weighted error", error)
        if error >= 0.5:
            t.note("No stump does better than a coin toss on these weights, so boosting stops")
            break
        # The stump's say in the vote: large when its weighted error is small.
        alpha = 0.5 * fmath.log((1.0 - error) / max(error, 1e-10))
        t.set("alpha", alpha)
        stumps.append(stump)
        alphas.append(alpha)
        plane.path("round " + str(round) + ": " + describe(stump), boundary(plane, stump))

        # Reweight: mistakes are multiplied by e^alpha, hits by e^-alpha, then all are scaled to sum to one.
        wrong = []
        right = []
        total = 0.0
        for i in range(n):
            vote = stump.predict(xs[i], ys[i])
            if vote != labels[i]:
                wrong.append(points[i])
            else:
                right.append(points[i])
            weights[i] *= fmath.exp(-alpha * labels[i] * vote)
            total += weights[i]
        for i in range(n):
            weights[i] /= total
            table.set_real(0, i, weights[i])
        plane.mark_all(right, "idle")
        plane.mark_all(wrong, "target")

        plane.set_field(21, 21, lambda x, y: score(stumps, alphas, x, y))
        mistakes = 0
        for i in range(n):
            if (1 if score(stumps, alphas, xs[i], ys[i]) > 0.0 else -1) != labels[i]:
                mistakes += 1
        chart.add("weighted error", round, error)
        chart.add("vote's error", round, mistakes / n)
        if error == 0.0:
            t.note("This stump alone classifies every point correctly, so there is nothing left to boost")
            break
    return stumps, alphas


def run(input: dict, t: Tracer) -> None:
    t.legend("target", "Misclassified")
    plane = t.plane("data", input["plane"])
    points = []
    labels = []
    for x, y, label in input["points"]:
        point = plane.add(float(x), float(y), str(len(points) + 1))
        plane.group(point, label)
        points.append(point)
        labels.append(1 if label == 1 else -1)
    table = t.table("weights", ["weight"], [str(i + 1) for i in range(len(points))])
    chart = t.plot("error", ["weighted error", "vote's error"], "round", "error")
    stumps, alphas = adaboost(plane, table, chart, t, points, labels, input["rounds"])

    # The final classifier is the weighted vote; show which points it still gets wrong.
    wrong = []
    for i in range(len(points)):
        if (1 if score(stumps, alphas, plane.x(points[i]), plane.y(points[i])) > 0.0 else -1) != labels[i]:
            wrong.append(points[i])
    plane.mark_all(points, "idle")
    plane.mark_all(wrong, "target")
    t.set("vote's mistakes", len(wrong))
