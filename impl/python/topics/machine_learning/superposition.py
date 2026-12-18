"""Superposition: a layer with 2 hidden numbers learns to carry more than 2 features, if the features are sparse.

The toy model squeezes n features through 2 hidden dimensions and back: h = W·x, then x' = ReLU(Wᵀ·h + b).
Column i of W is the direction feature i is given on the plane. Gradient descent with momentum trains W and
b on examples in which each feature is absent with probability `sparsity`, to rebuild every feature, each
weighted by its importance. Nothing tells the model how to arrange the directions: the pentagon is learned.
"""

from algoviz import Prng, TracedGrid, TracedPlane, TracedPlot, Tracer


def make_examples(prng: Prng, count: int, features: int, sparsity: float) -> list[list[float]]:
    """Each feature is 0 with probability `sparsity`, and otherwise uniform between 0 and 1."""
    examples = []
    for _ in range(count):
        x = []
        for _ in range(features):
            value = prng.next_double()
            keep = prng.next_double()
            x.append(value if keep >= sparsity else 0.0)
        examples.append(x)
    return examples


class ToyModel:
    """W has one row per hidden dimension and one column per feature; b has one bias per feature."""

    def __init__(self, features: int, hidden: int, prng: Prng, scale: float) -> None:
        self.w = [[prng.next_gaussian() * scale for _ in range(features)] for _ in range(hidden)]
        self.b = [0.0] * features
        self.w_velocity = [[0.0] * features for _ in range(hidden)]
        self.b_velocity = [0.0] * features

    def squeeze(self, x: list[float]) -> list[float]:
        """h = W·x: every feature present adds its own direction, scaled by its value."""
        h = []
        for row in self.w:
            total = 0.0
            for i in range(len(x)):
                total += row[i] * x[i]
            h.append(total)
        return h

    def scores(self, h: list[float]) -> list[float]:
        """Wᵀ·h + b: how far h reaches along each feature's direction, plus that feature's bias."""
        z = []
        for i in range(len(self.b)):
            total = self.b[i]
            for k in range(len(h)):
                total += self.w[k][i] * h[k]
            z.append(total)
        return z

    def rebuild(self, x: list[float]) -> list[float]:
        """x' = ReLU(Wᵀ·W·x + b). The ReLU throws away small negative leftovers from other features."""
        return [max(z, 0.0) for z in self.scores(self.squeeze(x))]

    def loss(self, examples: list[list[float]], importance: list[float]) -> float:
        """The squared error of the rebuilt features, each weighted by its importance, averaged over examples."""
        total = 0.0
        for x in examples:
            y = self.rebuild(x)
            for i in range(len(x)):
                total += importance[i] * (y[i] - x[i]) * (y[i] - x[i])
        return total / len(examples)

    def step(self, examples: list[list[float]], importance: list[float], rate: float, momentum: float) -> None:
        """One step of gradient descent with momentum on all the examples."""
        features = len(self.b)
        hidden = len(self.w)
        w_slope = [[0.0] * features for _ in range(hidden)]
        b_slope = [0.0] * features
        for x in examples:
            h = self.squeeze(x)
            z = self.scores(h)
            # The slope of the loss at each output; a ReLU that is switched off passes nothing back.
            delta = []
            for i in range(features):
                delta.append(2.0 * importance[i] * (z[i] - x[i]) if z[i] > 0.0 else 0.0)
            for i in range(features):
                b_slope[i] += delta[i]
            for k in range(hidden):
                back = 0.0  # the error as seen from hidden dimension k
                for i in range(features):
                    back += self.w[k][i] * delta[i]
                for i in range(features):
                    # W is used twice: to read h out (h[k] * delta[i]) and to write it (back * x[i]).
                    w_slope[k][i] += h[k] * delta[i] + back * x[i]
        count = len(examples)
        for k in range(hidden):
            for i in range(features):
                self.w_velocity[k][i] = momentum * self.w_velocity[k][i] - rate * w_slope[k][i] / count
                self.w[k][i] += self.w_velocity[k][i]
        for i in range(features):
            self.b_velocity[i] = momentum * self.b_velocity[i] - rate * b_slope[i] / count
            self.b[i] += self.b_velocity[i]

    def overlap(self, i: int, j: int) -> float:
        """(WᵀW)[i][j]: how strongly feature j shows up in the output for feature i."""
        total = 0.0
        for row in self.w:
            total += row[i] * row[j]
        return total


def draw(model: ToyModel, names: list[str], plane: TracedPlane, points: list[int]) -> None:
    """Each feature's direction as a point with a line from the origin."""
    for i in range(len(points)):
        x = model.w[0][i]
        y = model.w[1][i]
        plane.move(points[i], x, y)
        plane.path(names[i], [(0.0, 0.0), (x, y)])


def count_kept(model: ToyModel) -> int:
    """Features whose direction is at least half a unit long: the model rebuilds these."""
    kept = 0
    for i in range(len(model.b)):
        if model.overlap(i, i) >= 0.25:
            kept += 1
    return kept


def two_decimals(x: float) -> float:
    """x rounded to two decimals, so that the table shows short numbers."""
    scaled = x * 100.0
    whole = int(scaled + 0.5) if scaled >= 0.0 else -int(-scaled + 0.5)
    return whole / 100.0


def show_overlap(model: ToyModel, table: TracedGrid) -> None:
    """W transpose W, and the biases in a last column."""
    features = len(model.b)
    for i in range(features):
        for j in range(features):
            table.set_real(i, j, two_decimals(model.overlap(i, j)))
        table.set_real(i, features, two_decimals(model.b[i]))


def run(input: dict, t: Tracer) -> None:
    names = input["names"]
    importance = input["importance"]
    features = len(names)
    prng = Prng(input["seed"])
    examples = make_examples(prng, input["examples"], features, input["sparsity"])
    model = ToyModel(features, 2, prng, input["start"])

    plane = t.plane("directions", input["plane"])
    points = []
    for i in range(features):
        point = plane.add(model.w[0][i], model.w[1][i], names[i])
        plane.group(point, i)
        plane.path(names[i], [(0.0, 0.0), (model.w[0][i], model.w[1][i])])
        points.append(point)
    chart = t.plot("loss", ["loss"], "epoch", "weighted squared error")
    t.set("sparsity", input["sparsity"])
    t.set("epoch", 0)
    chart.add("loss", 0, model.loss(examples, importance))

    epochs = input["epochs"]
    every = input["every"]
    for epoch in range(1, epochs + 1):
        model.step(examples, importance, input["rate"], input["momentum"])
        if epoch % every == 0 or epoch == epochs:
            t.set("epoch", epoch)
            draw(model, names, plane, points)
            chart.add("loss", epoch, model.loss(examples, importance))

    # W transpose W: 1 on the diagonal means the feature is rebuilt, anything off it is interference.
    table = t.table("overlap", names, names + ["bias"])
    show_overlap(model, table)
    kept = count_kept(model)
    t.set("features kept", kept)
    if kept > 2:
        t.note(f"{kept} features share 2 dimensions: they cannot all be at right angles, so some of them overlap")
    else:
        t.note(f"{kept} of {features} features keep a direction; the others are left with almost none")
