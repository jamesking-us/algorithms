"""Gaussian mixture by expectation-maximisation: share each point among bell curves, then refit each curve to its share."""

from algoviz import TracedGrid, TracedPlane, TracedPlot, Tracer, fmath

# The colour of group k on the plane is the colour of state COLOURS[k], so a curve can match its points.
COLOURS = ["tree", "active", "done", "pivot"]
SAMPLES = 51

LOG_TWO_PI = fmath.log(2.0 * fmath.PI)


class Mixture:
    """A weighted sum of one-dimensional normal distributions."""

    def __init__(self, means: list[float], variances: list[float], weights: list[float]) -> None:
        self.means = means
        self.variances = variances
        self.weights = weights

    def log_part(self, k: int, x: float) -> float:
        """log(weight_k · N(x | mean_k, variance_k)): the log of component k's share of the density at x."""
        gap = x - self.means[k]
        return (fmath.log(self.weights[k]) - 0.5 * LOG_TWO_PI - 0.5 * fmath.log(self.variances[k])
                - gap * gap / (2.0 * self.variances[k]))

    def part(self, k: int, x: float) -> float:
        return fmath.exp(self.log_part(k, x))


def curve(plane: TracedPlane, mixture: Mixture, k: int) -> list[tuple[float, float]]:
    """Component k's weighted density, sampled across the plane. With k = -1, the whole mixture."""
    line = []
    for s in range(SAMPLES):
        x = plane.x_min() + (plane.x_max() - plane.x_min()) * s / (SAMPLES - 1)
        if k >= 0:
            y = mixture.part(k, x)
        else:
            y = 0.0
            for j in range(len(mixture.means)):
                y += mixture.part(j, x)
        line.append((x, y))
    return line


def expectation(xs: list[float], mixture: Mixture, shares: TracedGrid) -> tuple[list[list[float]], float]:
    """E step: each component's responsibility for each point, and the log-likelihood of the data.

    The responsibility of component k for point i is its share of the density at x_i. The
    shares are worked out from logarithms, shifted by the largest, so that none underflows.
    """
    count = len(mixture.means)
    resp = [[0.0] * len(xs) for _ in range(count)]
    log_likelihood = 0.0
    for i in range(len(xs)):
        logs = [mixture.log_part(k, xs[i]) for k in range(count)]
        top = max(logs)
        total = 0.0
        for k in range(count):
            resp[k][i] = fmath.exp(logs[k] - top)
            total += resp[k][i]
        for k in range(count):
            resp[k][i] /= total
            shares.set_real(k, i, resp[k][i])
        log_likelihood += top + fmath.log(total)
    return resp, log_likelihood


def maximisation(xs: list[float], resp: list[list[float]], mixture: Mixture, floor: float) -> None:
    """M step: refit every component to the points, each point counted by the component's responsibility for it."""
    for k in range(len(mixture.means)):
        amount = 0.0
        weighted_sum = 0.0
        for i in range(len(xs)):
            amount += resp[k][i]
            weighted_sum += resp[k][i] * xs[i]
        if amount < 1e-12:
            continue  # a component that explains nothing keeps its old parameters
        mean = weighted_sum / amount
        spread = 0.0
        for i in range(len(xs)):
            gap = xs[i] - mean
            spread += resp[k][i] * gap * gap
        mixture.means[k] = mean
        # A component that shrinks onto one point would have zero variance and infinite density.
        mixture.variances[k] = max(spread / amount, floor)
        mixture.weights[k] = amount / len(xs)


def em(
    plane: TracedPlane, shares: TracedGrid, parameters: TracedGrid, chart: TracedPlot, t: Tracer, points: list[int],
    mixture: Mixture, floor: float, iterations: int, tolerance: float, detailed: int,
) -> float:
    """Alternate the two steps until the log-likelihood stops rising. Return the last log-likelihood.

    The first `detailed` iterations show every responsibility; after that only the curves and
    the parameters are shown, and the responsibilities once more at the end.
    """
    xs = [plane.x(p) for p in points]
    count = len(mixture.means)
    centres = []
    for k in range(count):
        plane.path("component " + str(k + 1), curve(plane, mixture, k), state=COLOURS[k])
        centres.append(plane.add(mixture.means[k], mixture.part(k, mixture.means[k]), "mean " + str(k + 1), "diamond"))
        plane.group(centres[k], k)
    plane.path("mixture", curve(plane, mixture, -1), state="frontier")
    owner = [-1] * len(xs)
    previous = 0.0
    log_likelihood = 0.0
    resp: list[list[float]] = []
    skipped = False
    for iteration in range(1, iterations + 1):
        t.set("iteration", iteration)
        if iteration == detailed + 1:
            t.note("Skipping ahead: from here on the responsibilities are worked out without being shown")
        if iteration > detailed:
            skipped = True
            t.pause()
        resp, log_likelihood = expectation(xs, mixture, shares)
        t.resume()
        # Colour each point by the component most responsible for it.
        for i in range(len(xs)):
            best = 0
            for k in range(1, count):
                if resp[k][i] > resp[best][i]:
                    best = k
            if best != owner[i]:
                owner[i] = best
                plane.group(points[i], best)
        chart.add("log-likelihood", iteration - 1, log_likelihood)
        if iteration > 1 and log_likelihood - previous < tolerance:
            t.note("The log-likelihood rose by less than the tolerance: converged")
            break
        previous = log_likelihood

        maximisation(xs, resp, mixture, floor)
        for k in range(count):
            parameters.set_real(0, k, mixture.means[k])
            parameters.set_real(1, k, mixture.variances[k])
            parameters.set_real(2, k, mixture.weights[k])
            plane.path("component " + str(k + 1), curve(plane, mixture, k), state=COLOURS[k])
            plane.move(centres[k], mixture.means[k], mixture.part(k, mixture.means[k]))
        plane.path("mixture", curve(plane, mixture, -1), state="frontier")
    if skipped:
        for i in range(len(xs)):
            for k in range(count):
                shares.set_real(k, i, resp[k][i])
    return log_likelihood


def run(input: dict, t: Tracer) -> None:
    means = [float(m) for m in input["means"]]
    count = len(means)
    for k in range(count):
        t.legend(COLOURS[k], "Component " + str(k + 1))
    t.legend("frontier", "Mixture")
    plane = t.plane("data", input["plane"])
    points = [plane.add(float(x), 0.0) for x in input["points"]]
    names = [str(k + 1) for k in range(count)]
    shares = t.table("responsibility", names, [str(i + 1) for i in range(len(points))])
    parameters = t.table("parameters", ["mean", "variance", "weight"], names)
    mixture = Mixture(means, [float(input["variance"])] * count, [1.0 / count] * count)
    for k in range(count):
        parameters.set_real(0, k, mixture.means[k])
        parameters.set_real(1, k, mixture.variances[k])
        parameters.set_real(2, k, mixture.weights[k])
    chart = t.plot("likelihood", ["log-likelihood"], "iteration", "log-likelihood")
    em(plane, shares, parameters, chart, t, points, mixture, input["min_variance"], input["iterations"],
       input["tolerance"], input["detailed"])
