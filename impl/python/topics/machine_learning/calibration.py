"""Calibration: does a classifier that says "90% sure" turn out right 90% of the time?

The predictions are sorted into bins by confidence, and each bin's mean confidence is compared with the
share of its predictions that were right: the reliability diagram. The expected calibration error (ECE)
is the average gap. Temperature scaling then divides every score by one number T, chosen to minimise the
negative log-likelihood, and the diagram is drawn again. The predictions are made up by a stated rule.
"""

from algoviz import Prng, TracedGrid, TracedPlane, TracedPlot, Tracer, fmath

GOLDEN = 0.6180339887498949  # (sqrt(5) - 1) / 2


def make_predictions(prng: Prng, count: int, max_margin: float, rule: dict) -> tuple[list[float], list[bool]]:
    """The stand-in classifier. Each prediction has a true margin m: it is right with probability sigmoid(m).

    What the classifier reports is a distorted score: m times a factor ("scale"), or m * m / pivot ("twist"),
    which is too small below the pivot and too large above it.
    """
    scores = []
    right = []
    for _ in range(count):
        margin = max_margin * prng.next_double()
        chance = prng.next_double()
        right.append(chance < fmath.sigmoid(margin))
        if rule["kind"] == "scale":
            scores.append(margin * rule["factor"])
        else:
            scores.append(margin * margin / rule["pivot"])
    return scores, right


def log_sigmoid(x: float) -> float:
    """log(sigmoid(x)), arranged so that neither tail overflows."""
    if x >= 0.0:
        return -fmath.log(1.0 + fmath.exp(-x))
    return x - fmath.log(1.0 + fmath.exp(x))


def negative_log_likelihood(scores: list[float], right: list[bool], temperature: float) -> float:
    """The mean of -log(probability given to what actually happened), with every score divided by T."""
    total = 0.0
    for k in range(len(scores)):
        scaled = scores[k] / temperature
        total -= log_sigmoid(scaled) if right[k] else log_sigmoid(-scaled)
    return total / len(scores)


class Bins:
    """Predictions grouped by confidence, in equal slices of the range from 0.5 to 1."""

    def __init__(self, scores: list[float], right: list[bool], temperature: float, count: int) -> None:
        self.count = [0] * count
        self.confidence = [0.0] * count  # the sum of the confidences in the bin
        self.right = [0] * count
        self.total = len(scores)
        for k in range(len(scores)):
            confidence = fmath.sigmoid(scores[k] / temperature)
            b = min(count - 1, int((confidence - 0.5) * 2.0 * count))
            self.count[b] += 1
            self.confidence[b] += confidence
            if right[k]:
                self.right[b] += 1

    def mean_confidence(self, b: int) -> float:
        return self.confidence[b] / self.count[b]

    def accuracy(self, b: int) -> float:
        return self.right[b] / self.count[b]

    def expected_calibration_error(self) -> float:
        """The gap between confidence and accuracy in each bin, weighted by the share of predictions in it."""
        total = 0.0
        for b in range(len(self.count)):
            if self.count[b] > 0:
                gap = self.accuracy(b) - self.mean_confidence(b)
                total += self.count[b] * (gap if gap >= 0.0 else -gap)
        return total / self.total


def percent(x: float) -> int:
    """A share between 0 and 1 as a whole percentage."""
    return int(x * 100.0 + 0.5)


def show(bins: Bins, table: TracedGrid, diagram: TracedPlane, name: str, state: str) -> list[int]:
    """Fill the table and draw one point per bin on the reliability diagram, joined by a line."""
    points = []
    line = []
    for b in range(len(bins.count)):
        table.set(b, 0, bins.count[b])
        if bins.count[b] == 0:
            for column in range(1, 4):
                table.set_text(b, column, "-")
            continue
        confidence = bins.mean_confidence(b)
        accuracy = bins.accuracy(b)
        table.set(b, 1, percent(confidence))
        table.set(b, 2, percent(accuracy))
        table.set(b, 3, percent(accuracy) - percent(confidence))
        points.append(diagram.add(confidence, accuracy, None, "diamond"))
        line.append((confidence, accuracy))
    diagram.path(name, line, False, state)
    return points


def fit_temperature(scores: list[float], right: list[bool], low: float, high: float, steps: int, chart: TracedPlot) -> float:
    """Scan a grid of temperatures for the lowest loss, then close in on the minimum by golden-section search.

    The loss is convex in 1 / T, so it has a single valley in T and narrowing a bracket around it is safe.
    """
    width = (high - low) / (steps - 1)
    best = low
    best_loss = 0.0
    for k in range(steps):
        temperature = low + width * k
        loss = negative_log_likelihood(scores, right, temperature)
        chart.add("loss", temperature, loss)
        if k == 0 or loss < best_loss:
            best = temperature
            best_loss = loss
    a = max(low, best - width)
    b = min(high, best + width)
    left = b - GOLDEN * (b - a)
    right_side = a + GOLDEN * (b - a)
    left_loss = negative_log_likelihood(scores, right, left)
    right_loss = negative_log_likelihood(scores, right, right_side)
    while b - a > 1e-4:
        if left_loss < right_loss:
            b = right_side
            right_side = left
            right_loss = left_loss
            left = b - GOLDEN * (b - a)
            left_loss = negative_log_likelihood(scores, right, left)
        else:
            a = left
            left = right_side
            left_loss = right_loss
            right_side = a + GOLDEN * (b - a)
            right_loss = negative_log_likelihood(scores, right, right_side)
    return (a + b) / 2.0


def run(input: dict, t: Tracer) -> None:
    prng = Prng(input["seed"])
    scores, right = make_predictions(prng, input["count"], input["max_margin"], input["rule"])
    count = input["bins"]
    labels = [f"{50 + 50 * b // count}-{50 + 50 * (b + 1) // count}%" for b in range(count)]
    t.legend("target", "Before scaling")
    t.legend("done", "After scaling")

    diagram = t.plane("reliability", input["plane"])
    diagram.path("perfect calibration", [(0.5, 0.5), (1.0, 1.0)])
    table = t.table("bins", labels, ["count", "confidence %", "accuracy %", "gap"])
    before = Bins(scores, right, 1.0, count)
    points = show(before, table, diagram, "before", "target")
    error_before = before.expected_calibration_error()
    t.set("ECE before", error_before)
    t.set("loss before", negative_log_likelihood(scores, right, 1.0))

    chart = t.plot("loss", ["loss"], "temperature", "negative log-likelihood")
    search = input["search"]
    temperature = fit_temperature(scores, right, search["low"], search["high"], search["steps"], chart)
    t.set("temperature", temperature)
    t.set("loss after", negative_log_likelihood(scores, right, temperature))
    if 0.95 < temperature < 1.05:
        t.note("The best temperature is almost exactly 1: dividing by it changes almost nothing")
    elif temperature > 1.0:
        t.note("The best temperature is above 1: dividing by it pulls every confidence towards 50%")
    else:
        t.note("The best temperature is below 1: dividing by it pushes every confidence away from 50%")

    diagram.remove_all(points)
    after = Bins(scores, right, temperature, count)
    show(after, table, diagram, "after", "done")
    error_after = after.expected_calibration_error()
    t.set("ECE after", error_after)
    if error_before < 0.03:
        t.note("The classifier was already calibrated: every bin was within a few points of the diagonal, and still is")
    elif error_after < error_before / 2.0:
        t.note("One number was enough: the bins now lie along the diagonal, and no prediction changed its answer")
    else:
        t.note("One temperature cannot fix this: it moves every confidence the same way, and the errors here point both ways")
