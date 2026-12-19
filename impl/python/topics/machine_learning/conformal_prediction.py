"""Split conformal prediction: turning a classifier's scores into sets of classes with a coverage promise.

A calibration set the classifier has not seen gives one number per example: how far the classifier was from
being sure of the true class. A high quantile of those numbers becomes a threshold, and for a new example
every class that is not further off than the threshold goes into the prediction set. If the new examples
are like the calibration ones, the true class is in the set at least as often as was asked for.

The classifier itself is a stand-in: its scores are generated, stronger for the true class, plus noise.
"""

from algoviz import Prng, TracedGrid, TracedPlot, Tracer, fmath

EVERYTHING = 2.0  # a threshold no score can exceed: every class is included


def softmax(logits: list[float]) -> list[float]:
    exps = [fmath.exp(v) for v in logits]
    total = 0.0
    for e in exps:
        total += e
    return [e / total for e in exps]


class Example:
    """One example: its true class, and the probabilities the stand-in classifier gives to each class."""

    def __init__(self, prng: Prng, classes: int, strength: float) -> None:
        self.label = prng.next_int(classes)
        logits = []
        for k in range(classes):
            noise = prng.next_gaussian()
            logits.append((strength if k == self.label else 0.0) + noise)
        self.probabilities = softmax(logits)

    def score(self, k: int) -> float:
        """The non-conformity score of class k: 1 minus its probability. Small means "fits well"."""
        return 1.0 - self.probabilities[k]


def in_order(scores: list[float]) -> list[float]:
    """A sorted copy, smallest first, by insertion sort."""
    ordered = list(scores)
    for a in range(1, len(ordered)):
        b = a
        while b > 0 and ordered[b] < ordered[b - 1]:
            ordered[b], ordered[b - 1] = ordered[b - 1], ordered[b]
            b -= 1
    return ordered


def rank_needed(count: int, target: int) -> int:
    """Which of the sorted calibration scores to use: the ⌈(count + 1)·target/100⌉-th smallest.

    The "+ 1" stands for the new example itself; without it the sets come out slightly too small.
    """
    return ((count + 1) * target + 99) // 100


def threshold_from(ordered: list[float], rank: int) -> float:
    return ordered[rank - 1] if rank <= len(ordered) else EVERYTHING


def hundredths(x: float) -> int:
    return int(x * 100.0 + 0.5)


def run(input: dict, t: Tracer) -> None:
    names = input["classes"]
    classes = len(names)
    target = input["target"]
    count = input["calibration"]
    tests = input["test"]
    runs = input["runs"]
    shifted = input["test_strength"] != input["strength"]
    prng = Prng(input["seed"])
    t.legend("active", "In the prediction set")
    t.legend("target", "True class left out")
    t.set("coverage asked for %", target)
    t.set("calibration points", count)

    table: TracedGrid | None = None
    coverage: TracedPlot | None = None
    sizes: TracedPlot | None = None
    summary: TracedGrid | None = None
    lowest = tests  # the fewest and the most test sets that any one run covered
    highest = 0
    covered_overall = 0
    for attempt in range(runs):
        # Calibrate: score every calibration example by its true class, and read off the threshold.
        scores = []
        for _ in range(count):
            example = Example(prng, classes, input["strength"])
            scores.append(example.score(example.label))
        ordered = in_order(scores)
        rank = rank_needed(count, target)
        threshold = threshold_from(ordered, rank)
        if attempt == 0:
            ranks = t.plot("calibration scores", ["sorted scores", "threshold"], "rank", "calibration score")
            for k in range(count):
                ranks.add("sorted scores", k + 1, ordered[k])
            t.set("rank needed", rank)
            if rank <= count:
                ranks.add("threshold", 1, threshold)
                ranks.add("threshold", count, threshold)
                t.set("threshold", threshold)
                t.note(f"The calibration scores in order: the threshold is score number {rank} of {count}, so {rank} of the {count} fall at or below it")
            else:
                t.note(f"{count} calibration points are too few for {target}%: the rank needed, {rank}, is past the end, so every class has to go into every set")
            table = t.table("test points", [], names + ["set size"])
            coverage = t.plot("coverage", ["covered so far", "asked for"], "test points", "coverage %")
            sizes = t.plot("set size", ["average set size"], "test points", "classes per set")
            coverage.add("asked for", 0, target)
            coverage.add("asked for", tests, target)

        # Predict: a class goes into the set when its score is within the threshold.
        covered = 0
        size_total = 0
        for j in range(tests):
            example = Example(prng, classes, input["test_strength"])
            size = 0
            holds_truth = False
            row = -1
            if attempt == 0 and j < input["shown"]:
                row = table.add_row(f"{j + 1} {names[example.label]}")
            for k in range(classes):
                inside = example.score(k) <= threshold
                if inside:
                    size += 1
                    if k == example.label:
                        holds_truth = True
                if row >= 0:
                    table.set(row, k, hundredths(example.probabilities[k]))
                    if inside:
                        table.mark(row, k, "active")
                    elif k == example.label:
                        table.mark(row, k, "target")
            if row >= 0:
                table.set(row, classes, size)
            if holds_truth:
                covered += 1
            size_total += size
            if attempt == 0 and ((j + 1) % input["every"] == 0 or j + 1 == tests):
                coverage.add("covered so far", j + 1, covered * 100.0 / (j + 1))
                sizes.add("average set size", j + 1, size_total / (j + 1))

        if covered < lowest:
            lowest = covered
        if covered > highest:
            highest = covered
        covered_overall += covered
        if attempt == 0:
            t.set("coverage %", covered * 100.0 / tests)
            t.set("average set size", size_total / tests)
        if runs > 1:
            if attempt == 0:
                summary = t.table("runs", [], ["threshold", "coverage %", "average set size"])
                t.note(f"That was one calibration set. {runs - 1} more runs follow, each with fresh calibration and test points")
            line = summary.add_row(f"run {attempt + 1}")
            if rank <= count:
                summary.set_real(line, 0, threshold)
            else:
                summary.set_text(line, 0, "none")
            summary.set_real(line, 1, covered * 100.0 / tests)
            summary.set_real(line, 2, size_total / tests)
            if covered * 100 < target * tests:
                summary.mark(line, 1, "target")

    total = tests * runs
    met = covered_overall * 100 >= target * total
    if runs > 1:
        t.set("coverage over all runs %", covered_overall * 100.0 / total)
        t.note(f"Between {lowest} and {highest} of each run's {tests} test sets hold the true class: with {count} calibration points the threshold is partly luck")
    if met and runs > 1:
        t.note(f"Over all the runs {covered_overall} of the {total} test sets hold the true class; {target}% was asked for. The promise is about this average, not about any one run")
    elif met:
        t.note(f"{covered_overall} of the {total} test sets hold the true class; {target}% was asked for")
    elif shifted:
        t.note(f"The test points are not like the calibration points, so the promise no longer applies: only {covered_overall} of the {total} test sets hold the true class, short of {target}%")
    else:
        t.note(f"{covered_overall} of the {total} test sets hold the true class, below {target}%: the promise is an average over calibration sets, and a single test set can fall either side")
