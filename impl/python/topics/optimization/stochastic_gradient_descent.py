"""Stochastic gradient descent: fit a line by stepping on the slope of a few random points at a time, beside full-batch descent."""

from algoviz import Prng, TracedPlane, TracedPlot, Tracer


def mean_squared_error(xs: list[float], ys: list[float], w: float, b: float) -> float:
    """The average squared vertical distance from the points to the line y = w·x + b, over all the data."""
    total = 0.0
    for i in range(len(xs)):
        residual = (w * xs[i] + b) - ys[i]
        total += residual * residual
    return total / len(xs)


def gradient(xs: list[float], ys: list[float], batch: list[int], w: float, b: float) -> tuple[float, float]:
    """The slope of the mean squared error over the points in `batch` only: an estimate of the full slope."""
    sum_w = 0.0
    sum_b = 0.0
    for i in batch:
        residual = (w * xs[i] + b) - ys[i]
        sum_w += residual * xs[i]
        sum_b += residual
    return 2.0 * sum_w / len(batch), 2.0 * sum_b / len(batch)


def line(plane: TracedPlane, w: float, b: float) -> list[tuple[float, float]]:
    """The two ends of y = w·x + b at the left and right edges of the plane."""
    return [(plane.x_min(), w * plane.x_min() + b), (plane.x_max(), w * plane.x_max() + b)]


def train(
    plane: TracedPlane, chart: TracedPlot, t: Tracer, xs: list[float], ys: list[float], rate: float, decay: float,
    batch_size: int, epochs: int, prng: Prng,
) -> tuple[float, float, float, float]:
    """Train both fits for `epochs` passes over the data. Return the minibatch w, b and the full-batch w, b."""
    n = len(xs)
    every = list(range(n))
    w, b = 0.0, 0.0  # the minibatch fit
    full_w, full_b = 0.0, 0.0  # the full-batch fit
    plane.path("minibatch fit", line(plane, w, b), state="tree")
    plane.path("full-batch fit", line(plane, full_w, full_b), state="active")
    start_error = mean_squared_error(xs, ys, w, b)
    chart.add("minibatch", 0, start_error)
    chart.add("full batch", 0, start_error)
    updates = 0

    for epoch in range(epochs):
        t.set("epoch", epoch + 1)
        step = rate / (1.0 + decay * epoch)  # the learning rate, shrinking from one epoch to the next if decay > 0
        t.set("rate", step)
        # A fresh random order each epoch; consecutive slices of it are the batches.
        order = list(range(n))
        prng.shuffle(order)
        for first in range(0, n, batch_size):
            batch = order[first : first + batch_size]
            plane.mark_all(batch, "frontier")
            slope_w, slope_b = gradient(xs, ys, batch, w, b)
            w -= step * slope_w
            b -= step * slope_b
            updates += 1
            plane.path("minibatch fit", line(plane, w, b), state="tree")
            chart.add("minibatch", epoch + (first + len(batch)) / n, mean_squared_error(xs, ys, w, b))
            plane.mark_all(batch, "idle")
        t.set("minibatch updates", updates)

        # Full-batch descent takes one step per pass, on the exact slope.
        slope_w, slope_b = gradient(xs, ys, every, full_w, full_b)
        full_w -= step * slope_w
        full_b -= step * slope_b
        plane.path("full-batch fit", line(plane, full_w, full_b), state="active")
        chart.add("full batch", epoch + 1, mean_squared_error(xs, ys, full_w, full_b))

    t.set("w", w)
    t.set("b", b)
    return w, b, full_w, full_b


def run(input: dict, t: Tracer) -> None:
    plane = t.plane("data", input["plane"])
    xs = [float(x) for x, _ in input["points"]]
    ys = [float(y) for _, y in input["points"]]
    for i in range(len(xs)):
        plane.add(xs[i], ys[i])
    t.legend("frontier", "In this batch")
    t.legend("tree", "Minibatch fit")
    t.legend("active", "Full-batch fit")
    chart = t.plot("error", ["minibatch", "full batch"], "epoch", "mean squared error")
    train(plane, chart, t, xs, ys, input["rate"], input["decay"], input["batch_size"], input["epochs"],
          Prng(input["seed"]))
