"""Denoising diffusion: destroy a shape with noise a little at a time, then make new samples by undoing it.

Forward, each step shrinks every point slightly and adds Gaussian noise, until the shape is a blob.
Backward, generation starts from fresh noise and steps back; each step needs the score, the direction in
which the noised data are more likely. A real model learns the score with a network. Here the data are a
few known points, so the noised data are exactly a mixture of Gaussians and its score is computed in closed
form: no network is trained.
"""

from algoviz import Prng, TracedPlane, TracedPlot, Tracer, fmath


def square_root(x: float) -> float:
    """Newton's method for the square root, written out so every language rounds the same way."""
    if x <= 0.0:
        return 0.0
    guess = x if x > 1.0 else 1.0
    for _ in range(60):
        guess = 0.5 * (guess + x / guess)
    return guess


class Schedule:
    """How much noise each step adds. beta[t] rises in a straight line; signal[t] is what is left of the data."""

    def __init__(self, steps: int, first: float, last: float) -> None:
        self.steps = steps
        self.beta = [0.0]  # index 0 is the clean data: no noise yet
        self.signal = [1.0]  # the product of (1 - beta) so far, usually written alpha-bar
        for t in range(1, steps + 1):
            beta = first if steps == 1 else first + (last - first) * (t - 1) / (steps - 1)
            self.beta.append(beta)
            self.signal.append(self.signal[t - 1] * (1.0 - beta))


def noise_step(x: float, y: float, beta: float, prng: Prng) -> tuple[float, float]:
    """One forward step: keep sqrt(1 - beta) of the point and add noise of variance beta."""
    keep = square_root(1.0 - beta)
    spread = square_root(beta)
    noise_x = prng.next_gaussian()
    noise_y = prng.next_gaussian()
    return keep * x + spread * noise_x, keep * y + spread * noise_y


def score(x: float, y: float, data: list[list[float]], signal: float) -> tuple[float, float]:
    """The exact score of the noised data at (x, y): the slope of the log of their density.

    After noising, data point d is a Gaussian centred on sqrt(signal) * d with variance 1 - signal. The score
    of that mixture points from (x, y) towards a weighted average of the centres, nearer ones weighing more.
    """
    scale = square_root(signal)
    variance = 1.0 - signal
    exponents = []
    for d in data:
        dx = x - scale * d[0]
        dy = y - scale * d[1]
        exponents.append(-(dx * dx + dy * dy) / (2.0 * variance))
    top = exponents[0]
    for e in exponents:
        top = max(top, e)
    total = 0.0
    mean_x = 0.0
    mean_y = 0.0
    for k in range(len(data)):
        weight = fmath.exp(exponents[k] - top)
        total += weight
        mean_x += weight * scale * data[k][0]
        mean_y += weight * scale * data[k][1]
    return (mean_x / total - x) / variance, (mean_y / total - y) / variance


def denoise_step(x: float, y: float, data: list[list[float]], schedule: Schedule, t: int, prng: Prng) -> tuple[float, float]:
    """One backward step from level t to t - 1: move along the score, undo the shrinking, add a little noise back."""
    beta = schedule.beta[t]
    score_x, score_y = score(x, y, data, schedule.signal[t])
    grow = square_root(1.0 - beta)
    mean_x = (x + beta * score_x) / grow
    mean_y = (y + beta * score_y) / grow
    if t == 1:
        return mean_x, mean_y  # the last step adds no noise
    spread = square_root(beta)
    noise_x = prng.next_gaussian()
    noise_y = prng.next_gaussian()
    return mean_x + spread * noise_x, mean_y + spread * noise_y


def distance_to_data(xs: list[float], ys: list[float], data: list[list[float]], signal: float) -> float:
    """The mean squared distance from each point to the nearest data point, shrunk as that noise level shrinks it.

    At level 0 this is the distance to the data themselves: 0 when every point sits on the shape.
    """
    scale = square_root(signal)
    total = 0.0
    for i in range(len(xs)):
        best = -1.0
        for d in data:
            dx = xs[i] - scale * d[0]
            dy = ys[i] - scale * d[1]
            square = dx * dx + dy * dy
            if best < 0.0 or square < best:
                best = square
        total += best
    return total / len(xs)


def show(plane: TracedPlane, points: list[int], xs: list[float], ys: list[float]) -> None:
    for i in range(len(points)):
        plane.move(points[i], xs[i], ys[i])


def run(input: dict, t: Tracer) -> None:
    data = input["data"]
    steps = input["steps"]
    every = input["every"]
    schedule = Schedule(steps, input["beta_first"], input["beta_last"])
    prng = Prng(input["seed"])
    t.legend("target", "Data")
    t.legend("active", "Sample")

    # Forward: the data themselves are noised, step by step.
    noising = t.plane("noising", input["plane"])
    chart = t.plot("distance", ["noising", "sampling"], "noise level", "squared distance to the nearest data point")
    xs = [d[0] for d in data]
    ys = [d[1] for d in data]
    cloud = [noising.add(xs[i], ys[i]) for i in range(len(data))]
    noising.mark_all(cloud, "target")
    t.set("noise level", 0)
    chart.add("noising", 0, 0.0)
    for level in range(1, steps + 1):
        for i in range(len(data)):
            xs[i], ys[i] = noise_step(xs[i], ys[i], schedule.beta[level], prng)
        if level % every == 0 or level == steps:
            t.set("noise level", level)
            t.set("signal left", schedule.signal[level])
            show(noising, cloud, xs, ys)
            chart.add("noising", level, distance_to_data(xs, ys, data, schedule.signal[level]))
    t.note("The shape is gone: what is left is almost pure noise, whatever the data were")

    # Backward: start from fresh noise and step back with the score of the noised data.
    sampling = t.plane("sampling", input["plane"])
    shape = [sampling.add(d[0], d[1], None, "diamond") for d in data]
    sampling.mark_all(shape, "target")
    count = input["samples"]
    sx = []
    sy = []
    for _ in range(count):
        sx.append(prng.next_gaussian())
        sy.append(prng.next_gaussian())
    samples = [sampling.add(sx[i], sy[i]) for i in range(count)]
    sampling.mark_all(samples, "active")
    t.set("noise level", steps)
    t.set("signal left", schedule.signal[steps])
    chart.add("sampling", steps, distance_to_data(sx, sy, data, schedule.signal[steps]))
    for level in range(steps, 0, -1):
        for i in range(count):
            sx[i], sy[i] = denoise_step(sx[i], sy[i], data, schedule, level, prng)
        if (level - 1) % every == 0:
            t.set("noise level", level - 1)
            t.set("signal left", schedule.signal[level - 1])
            show(sampling, samples, sx, sy)
            chart.add("sampling", level - 1, distance_to_data(sx, sy, data, schedule.signal[level - 1]))
    off = distance_to_data(sx, sy, data, 1.0)
    t.set("distance to the data", off)
    if off < 0.01:
        t.note("Every sample has landed on the shape, at or right beside a data point: the exact score of a small data set can only give that data back")
    else:
        t.note("The steps were too coarse: the samples stop short of the shape, between the data points")
