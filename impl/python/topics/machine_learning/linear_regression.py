"""Linear regression: fit the line y = w·x + b to points by gradient descent on the mean squared error."""

from algoviz import TracedPlane, TracedPlot, Tracer


def mean_squared_error(xs: list[float], ys: list[float], w: float, b: float) -> float:
    """The average of the squared vertical distances from the points to the line."""
    total = 0.0
    for i in range(len(xs)):
        residual = (w * xs[i] + b) - ys[i]
        total += residual * residual
    return total / len(xs)


def gradient(xs: list[float], ys: list[float], w: float, b: float) -> tuple[float, float]:
    """How fast the error grows as w grows, and as b grows."""
    sum_w = 0.0
    sum_b = 0.0
    for i in range(len(xs)):
        residual = (w * xs[i] + b) - ys[i]
        sum_w += residual * xs[i]
        sum_b += residual
    return 2.0 * sum_w / len(xs), 2.0 * sum_b / len(xs)


def closed_form(xs: list[float], ys: list[float]) -> tuple[float, float]:
    """The least-squares line worked out directly: w = covariance(x, y) / variance(x)."""
    sum_x = 0.0
    sum_y = 0.0
    for i in range(len(xs)):
        sum_x += xs[i]
        sum_y += ys[i]
    mean_x = sum_x / len(xs)
    mean_y = sum_y / len(xs)
    if min(xs) == max(xs):
        return 0.0, mean_y  # every x is the same: no slope can be measured, so take the flat line
    covariance = 0.0
    variance = 0.0
    for i in range(len(xs)):
        covariance += (xs[i] - mean_x) * (ys[i] - mean_y)
        variance += (xs[i] - mean_x) * (xs[i] - mean_x)
    w = covariance / variance
    return w, mean_y - w * mean_x


def line(plane: TracedPlane, w: float, b: float) -> list[tuple[float, float]]:
    """The two ends of y = w·x + b at the left and right edges of the plane."""
    return [(plane.x_min(), w * plane.x_min() + b), (plane.x_max(), w * plane.x_max() + b)]


def linear_regression(
    plane: TracedPlane, chart: TracedPlot, t: Tracer, xs: list[float], ys: list[float], rate: float, steps: int
) -> tuple[float, float]:
    """Start from a flat line and take `steps` steps downhill on the error. Return w and b."""
    w = 0.0
    b = 0.0
    plane.path("fit", line(plane, w, b))
    chart.add("error", 0, mean_squared_error(xs, ys, w, b))
    for step in range(1, steps + 1):
        slope_w, slope_b = gradient(xs, ys, w, b)
        w -= rate * slope_w
        b -= rate * slope_b
        plane.path("fit", line(plane, w, b))
        t.set("w", w)
        t.set("b", b)
        chart.add("error", step, mean_squared_error(xs, ys, w, b))
    return w, b


def run(input: dict, t: Tracer) -> None:
    plane = t.plane("data", input["plane"])
    xs = [float(x) for x, _ in input["points"]]
    ys = [float(y) for _, y in input["points"]]
    for i in range(len(xs)):
        plane.add(xs[i], ys[i])
    chart = t.plot("error", ["error"], "step", "mean squared error")
    linear_regression(plane, chart, t, xs, ys, input["learning_rate"], input["steps"])
    if input["compare"]:
        exact_w, exact_b = closed_form(xs, ys)
        plane.path("exact", line(plane, exact_w, exact_b), state="path")
        t.set("exact w", exact_w)
        t.set("exact b", exact_b)
        t.note("The exact line is the least-squares answer worked out directly: compare its w and b with the fit")
