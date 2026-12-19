"""Shapley values: sharing out one prediction among the features that produced it.

The features are added to a baseline one at a time, in some order, and each is credited with the amount the
model's output moves when it joins. That amount depends on the order, so it is averaged over every ordering
(or, as an estimate, over a few orderings drawn at random). A feature that has not joined yet is "absent":
the model is given its baseline value instead of its real one.
"""

from algoviz import Prng, TracedGrid, TracedPlot, Tracer

SAME = 1e-9  # two contributions closer than this are treated as equal


class Model:
    """A sum of products: output = bias + Σ weight·(the product of the inputs the term names)."""

    def __init__(self, spec: dict) -> None:
        self.bias = float(spec["bias"])
        self.weights = [float(term["weight"]) for term in spec["terms"]]
        self.members = [list(term["of"]) for term in spec["terms"]]

    def output(self, x: list[float]) -> float:
        total = self.bias
        for k in range(len(self.weights)):
            product = self.weights[k]
            for i in self.members[k]:
                product *= x[i]
            total += product
        return total


def coalition_output(model: Model, point: list[float], baseline: list[float], coalition: int) -> float:
    """The model's output with the coalition's features at their real values and the rest at the baseline.

    A coalition is a set of features, held as a bit mask: bit i is set when feature i has joined.
    """
    mixed = []
    for i in range(len(point)):
        mixed.append(point[i] if (coalition >> i) & 1 == 1 else baseline[i])
    return model.output(mixed)


def coalition_name(names: list[str], coalition: int) -> str:
    present = [names[i] for i in range(len(names)) if (coalition >> i) & 1 == 1]
    return "+".join(present) if len(present) > 0 else "none"


def ordering_name(names: list[str], order: list[int]) -> str:
    return ", ".join(names[i] for i in order)


def next_ordering(order: list[int]) -> bool:
    """Rearranges `order` into the next ordering in dictionary order; False if it was the last one."""
    i = len(order) - 2
    while i >= 0 and order[i] > order[i + 1]:
        i -= 1
    if i < 0:
        return False
    j = len(order) - 1
    while order[j] < order[i]:
        j -= 1
    order[i], order[j] = order[j], order[i]
    lo = i + 1
    hi = len(order) - 1
    while lo < hi:
        order[lo], order[hi] = order[hi], order[lo]
        lo += 1
        hi -= 1
    return True


def contributions(outputs: list[float], order: list[int]) -> list[float]:
    """What each feature adds when the features join in this order, indexed by feature."""
    gains = [0.0] * len(order)
    coalition = 0
    for feature in order:
        joined = coalition | (1 << feature)
        gains[feature] = outputs[joined] - outputs[coalition]
        coalition = joined
    return gains


def exact_values(outputs: list[float], count: int) -> list[float]:
    """The Shapley values: each feature's contribution averaged over every ordering."""
    totals = [0.0] * count
    order = list(range(count))
    orderings = 0
    while True:
        gains = contributions(outputs, order)
        for i in range(count):
            totals[i] += gains[i]
        orderings += 1
        if not next_ordering(order):
            break
    return [total / orderings for total in totals]


def interchangeable(outputs: list[float], count: int, a: int, b: int) -> bool:
    """Whether a and b always add the same amount to any coalition that holds neither of them."""
    for coalition in range(1 << count):
        if (coalition >> a) & 1 == 1 or (coalition >> b) & 1 == 1:
            continue
        if abs(outputs[coalition | (1 << a)] - outputs[coalition | (1 << b)]) > SAME:
            return False
    return True


class Walk:
    """The traced part: orderings are walked one at a time and the running averages kept."""

    def __init__(self, t: Tracer, names: list[str], outputs: list[float], coalitions: TracedGrid) -> None:
        self.t = t
        self.names = names
        self.outputs = outputs
        self.coalitions = coalitions
        self.orderings: TracedGrid = t.table("orderings", [], names)
        self.chart: TracedPlot = t.plot("running average", names, "orderings so far", "average contribution")
        self.totals = [0.0] * len(names)
        self.seen = 0
        self.order_matters = False
        self.first: list[float] = []

    def take(self, order: list[int]) -> None:
        """Adds the features in this order, crediting each with the change in output as it joins."""
        row = self.orderings.add_row(ordering_name(self.names, order))
        gains = contributions(self.outputs, order)
        coalition = 0
        for feature in order:
            coalition |= 1 << feature
            self.coalitions.mark(coalition, 0, "active")
            self.orderings.set_real(row, feature, gains[feature])
        coalition = 0
        for feature in order:
            coalition |= 1 << feature
            self.coalitions.mark(coalition, 0, "idle")
        if self.seen == 0:
            self.first = gains
        self.seen += 1
        for i in range(len(self.names)):
            if abs(gains[i] - self.first[i]) > SAME:
                self.order_matters = True
            self.totals[i] += gains[i]
            self.chart.add(self.names[i], self.seen, self.totals[i] / self.seen)
        self.t.set("orderings", self.seen)

    def averages(self) -> list[float]:
        return [total / self.seen for total in self.totals]


def run(input: dict, t: Tracer) -> None:
    names = input["features"]
    count = len(names)
    point = [float(v) for v in input["point"]]
    baseline = [float(v) for v in input["baseline"]]
    model = Model(input["model"])
    samples = input["samples"]
    t.legend("active", "Coalitions this ordering passes through")
    t.legend("done", "Interchangeable features")
    t.legend("target", "Furthest from the exact value")

    columns = ["value here", "baseline", "estimate", "exact"] if samples > 0 else ["value here", "baseline", "Shapley value"]
    features = t.table("features", names, columns)
    for i in range(count):
        features.set_real(i, 0, point[i])
        features.set_real(i, 1, baseline[i])

    # The model is run once for every coalition: members at their real values, the rest at the baseline.
    coalitions = t.table("coalitions", [coalition_name(names, c) for c in range(1 << count)], ["model output"])
    outputs = []
    for coalition in range(1 << count):
        outputs.append(coalition_output(model, point, baseline, coalition))
        coalitions.set_real(coalition, 0, outputs[coalition])
    everyone = (1 << count) - 1
    gap = outputs[everyone] - outputs[0]
    t.set("baseline output", outputs[0])
    t.set("prediction", outputs[everyone])
    t.set("prediction - baseline output", gap)
    t.note("Each ordering adds the features to the baseline one at a time; a feature is credited with the change in output when it joins")

    walk = Walk(t, names, outputs, coalitions)
    if samples > 0:
        prng = Prng(input["seed"])
        for _ in range(samples):
            order = list(range(count))
            prng.shuffle(order)
            walk.take(order)
    else:
        order = list(range(count))
        while True:
            walk.take(order)
            if not next_ordering(order):
                break

    values = walk.averages()
    total = 0.0
    for i in range(count):
        features.set_real(i, 2, values[i])
        total += values[i]
    t.set("sum of values", total)

    if samples > 0:
        exact = exact_values(outputs, count)
        worst = 0
        for i in range(count):
            features.set_real(i, 3, exact[i])
            if abs(values[i] - exact[i]) > abs(values[worst] - exact[worst]):
                worst = i
        error = abs(values[worst] - exact[worst])
        t.set("largest error", error)
        if error > SAME:
            features.mark(worst, 2, "target")
            t.note(f"{samples} sampled orderings still add up to the gap exactly, because every single ordering does; the split between features is what is off, most for {names[worst]}")
        else:
            t.note(f"{samples} sampled orderings happen to give the exact values here")
        return

    twins = False
    for a in range(count):
        for b in range(a + 1, count):
            if interchangeable(outputs, count, a, b) and abs(values[a]) > SAME:
                features.mark(a, 2, "done")
                features.mark(b, 2, "done")
                twins = True
                t.note(f"{names[a]} and {names[b]} add the same amount to every coalition that has neither, so they get equal credit")
    if not walk.order_matters:
        t.note("Every ordering gives each feature the same contribution: with no interactions in the model, order does not matter")
    elif not twins:
        t.note(f"What a feature adds depends on who joined before it; its Shapley value is the average over all {walk.seen} orderings")
    if abs(total - gap) <= SAME:
        t.note("The values add up to the prediction minus the baseline output: nothing is left over and nothing is counted twice")
