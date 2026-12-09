"""Gradient boosting: fit a one-split tree to what the model still gets wrong, add a fraction of it, and repeat."""

from dataclasses import dataclass

from algoviz import TracedPlane, TracedPlot, Tracer


@dataclass
class Stump:
    """A regression tree with one split: `left` for x below the threshold, `right` from it on."""

    threshold: float
    left: float
    right: float

    def predict(self, x: float) -> float:
        return self.left if x < self.threshold else self.right


def fit_stump(xs: list[float], targets: list[float]) -> Stump | None:
    """The stump with the smallest squared error on the targets. None if every x is the same.

    Each side predicts the mean of its targets. A threshold is tried halfway between each two
    neighbouring x values; of equally good ones the first wins.
    """
    values = sorted(set(xs))
    best = None
    best_error = 0.0
    for k in range(len(values) - 1):
        threshold = (values[k] + values[k + 1]) / 2.0
        left_sum = 0.0
        left_count = 0
        right_sum = 0.0
        right_count = 0
        for i in range(len(xs)):
            if xs[i] < threshold:
                left_sum += targets[i]
                left_count += 1
            else:
                right_sum += targets[i]
                right_count += 1
        stump = Stump(threshold, left_sum / left_count, right_sum / right_count)
        error = 0.0
        for i in range(len(xs)):
            miss = targets[i] - stump.predict(xs[i])
            error += miss * miss
        if best is None or error < best_error:
            best = stump
            best_error = error
    return best


def model_value(base: float, rate: float, stumps: list[Stump], x: float) -> float:
    """What the boosted model predicts at x: the starting constant plus a fraction of every stump, in order."""
    value = base
    for stump in stumps:
        value += rate * stump.predict(x)
    return value


def model_line(plane: TracedPlane, base: float, rate: float, stumps: list[Stump]) -> list[tuple[float, float]]:
    """The model as a staircase across the plane: flat between thresholds, a step at each one."""
    thresholds = sorted({stump.threshold for stump in stumps})
    line = []
    start = plane.x_min()
    for threshold in thresholds:
        value = model_value(base, rate, stumps, start)
        line.append((start, value))
        line.append((threshold, value))
        start = threshold
    value = model_value(base, rate, stumps, start)
    line.append((start, value))
    line.append((plane.x_max(), value))
    return line


def stump_line(plane: TracedPlane, stump: Stump) -> list[tuple[float, float]]:
    return [
        (plane.x_min(), stump.left), (stump.threshold, stump.left),
        (stump.threshold, stump.right), (plane.x_max(), stump.right),
    ]


def mean_squared_error(residuals: list[float]) -> float:
    total = 0.0
    for r in residuals:
        total += r * r
    return total / len(residuals)


def gradient_boosting(
    data: TracedPlane, errors: TracedPlane, chart: TracedPlot, t: Tracer, xs: list[float], ys: list[float],
    rate: float, rounds: int,
) -> tuple[float, list[Stump]]:
    """Boost stumps for squared error. Return the starting constant and the stumps, in the order they were added."""
    # Start from the best constant: the mean.
    base = 0.0
    for y in ys:
        base += y
    base /= len(ys)
    stumps: list[Stump] = []
    data.path("model", model_line(data, base, rate, stumps), state="path")

    # For squared error the negative gradient is the residual: what is still left to explain.
    predictions = [base] * len(xs)
    residuals = [ys[i] - base for i in range(len(xs))]
    points = [errors.add(xs[i], residuals[i]) for i in range(len(xs))]
    chart.add("error", 0, mean_squared_error(residuals))

    for round in range(1, rounds + 1):
        t.set("round", round)
        stump = fit_stump(xs, residuals)
        if stump is None:
            t.note("Every point has the same x, so no stump can split them: the mean is already the best model")
            break
        errors.path("stump", stump_line(errors, stump), state="active")
        t.set("threshold", stump.threshold)
        stumps.append(stump)
        # Add a fraction of the stump to the model; every residual shrinks by that much of the stump.
        for i in range(len(xs)):
            predictions[i] += rate * stump.predict(xs[i])
            residuals[i] = ys[i] - predictions[i]
            errors.move(points[i], xs[i], residuals[i])
        data.path("model", model_line(data, base, rate, stumps), state="path")
        chart.add("error", round, mean_squared_error(residuals))
    return base, stumps


def run(input: dict, t: Tracer) -> None:
    t.legend("path", "Model")
    t.legend("active", "Stump")
    data = t.plane("data", input["plane"])
    xs = []
    ys = []
    for x, y in input["points"]:
        data.add(float(x), float(y))
        xs.append(float(x))
        ys.append(float(y))
    errors = t.plane("residuals", input["residual_plane"])
    chart = t.plot("error", ["error"], "round", "mean squared error")
    t.set("learning rate", input["learning_rate"])
    gradient_boosting(data, errors, chart, t, xs, ys, input["learning_rate"], input["rounds"])
