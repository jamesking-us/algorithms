"""Integrated gradients: credit each input feature with its share of the change in a model's output.

The plain gradient says how the output moves for a tiny change at the input itself, and says nothing when the
model is saturated there. Integrated gradients walks a straight line from a baseline input to the real one, takes
the gradient at m points along it, and credits feature i with (x_i - baseline_i) times the average gradient: a
Riemann sum for the integral of the gradient along the path. The credits add up to f(x) - f(baseline).
"""

from algoviz import TracedPlot, Tracer, fmath


class Model:
    """f(x) = link(bias + Σ weight·(the product of the inputs the term names)), with the identity or the sigmoid
    as the link. Small enough that its gradient can be written out by hand."""

    def __init__(self, spec: dict) -> None:
        self.bias = float(spec["bias"])
        self.weights = [float(term["weight"]) for term in spec["terms"]]
        self.members = [list(term["of"]) for term in spec["terms"]]
        self.sigmoid = spec["link"] == "sigmoid"

    def inner(self, x: list[float]) -> float:
        total = self.bias
        for k in range(len(self.weights)):
            product = self.weights[k]
            for i in self.members[k]:
                product *= x[i]
            total += product
        return total

    def output(self, x: list[float]) -> float:
        z = self.inner(x)
        return fmath.sigmoid(z) if self.sigmoid else z

    def gradient(self, x: list[float]) -> list[float]:
        """∂f/∂x_i for every feature: the chain rule through the link, then each term's other factors."""
        slopes = [0.0] * len(x)
        for k in range(len(self.weights)):
            for i in self.members[k]:
                product = self.weights[k]
                for other in self.members[k]:
                    if other != i:
                        product *= x[other]
                slopes[i] += product
        if self.sigmoid:
            s = fmath.sigmoid(self.inner(x))
            for i in range(len(x)):
                slopes[i] *= s * (1.0 - s)
        return slopes


def three_places(x: float) -> str:
    """A non-negative number as text with three decimals, the same in every language."""
    thousandths = int(x * 1000.0 + 0.5)
    return f"{thousandths // 1000}.{thousandths // 100 % 10}{thousandths // 10 % 10}{thousandths % 10}"


def factorial(n: int) -> int:
    result = 1
    for k in range(2, n + 1):
        result *= k
    return result


def shapley(model: Model, point: list[float], baseline: list[float]) -> list[float]:
    """Exact Shapley values against the same baseline, by the weighted sum over coalitions, for comparison."""
    n = len(point)
    outputs = []
    for coalition in range(1 << n):
        mixed = [point[i] if (coalition >> i) & 1 == 1 else baseline[i] for i in range(n)]
        outputs.append(model.output(mixed))
    values = [0.0] * n
    for i in range(n):
        for coalition in range(1 << n):
            if (coalition >> i) & 1 == 1:
                continue
            size = 0
            for j in range(n):
                size += (coalition >> j) & 1
            share = factorial(size) * factorial(n - size - 1) / factorial(n)
            values[i] += share * (outputs[coalition | (1 << i)] - outputs[coalition])
    return values


def integrated_gradients(model: Model, point: list[float], baseline: list[float], steps: int, names: list[str],
                         path: TracedPlot, path_series: str, so_far: TracedPlot) -> list[float]:
    """The midpoint rule: the gradient at the middle of each of m equal pieces of the path, alpha = 0.5/m, 1.5/m, ...,
    (m - 0.5)/m of the way from the baseline to the input."""
    n = len(point)
    sums = [0.0] * n
    for k in range(1, steps + 1):
        alpha = (k - 0.5) / steps
        between = [baseline[i] + alpha * (point[i] - baseline[i]) for i in range(n)]
        slopes = model.gradient(between)
        path.add(path_series, alpha, model.output(between))
        for i in range(n):
            sums[i] += slopes[i]
            so_far.add(names[i], alpha, (point[i] - baseline[i]) * sums[i] / steps)
    return [(point[i] - baseline[i]) * sums[i] / steps for i in range(n)]


def run(input: dict, t: Tracer) -> None:
    names = input["features"]
    n = len(names)
    model = Model(input["model"])
    point = [float(v) for v in input["point"]]
    baselines = input["baselines"]
    steps = input["steps"]
    t.legend("target", "Gradient near zero, feature still matters")

    columns = ["input", "gradient", "grad x input"]
    for b in baselines:
        columns += [f"baseline {b['name']}", f"IG from {b['name']}", f"Shapley from {b['name']}"]
    table = t.table("features", names, columns)
    slopes = model.gradient(point)
    plain = 0.0
    for i in range(n):
        table.set_real(i, 0, point[i])
        table.set_real(i, 1, slopes[i])
        table.set_real(i, 2, slopes[i] * point[i])
        plain += slopes[i] * point[i]
    t.set("sum of grad x input", plain)
    prediction = model.output(point)
    t.set("f(input)", prediction)

    path = t.plot("along the path", [f"from {b['name']}" for b in baselines], "alpha", "model output")
    path.reference("f(input)", prediction)
    t.note(f"Gradient times input uses the slope at the input alone. Integrated gradients averages the slope at {steps} points on the straight path from a baseline")

    for c in range(len(baselines)):
        baseline = [float(v) for v in baselines[c]["values"]]
        name = baselines[c]["name"]
        column = 3 + 3 * c
        for i in range(n):
            table.set_real(i, column, baseline[i])
        start = model.output(baseline)
        path.reference(f"f({name})", start)
        so_far = t.plot(f"attribution from {name}", names, "alpha", "attribution so far")
        credits = integrated_gradients(model, point, baseline, steps, names, path, f"from {name}", so_far)
        values = shapley(model, point, baseline)
        total = 0.0
        for i in range(n):
            table.set_real(i, column + 1, credits[i])
            table.set_real(i, column + 2, values[i])
            total += credits[i]
        gap = prediction - start
        t.set(f"f(input) - f({name})", gap)
        t.set(f"sum of IG from {name}", total)
        error = total - gap if total >= gap else gap - total
        if error <= 0.01 * (gap if gap >= 0.0 else -gap) + 1e-9:
            t.note(f"From {name}: the attributions add up to f(input) - f({name}), as completeness promises")
        else:
            t.note(f"From {name}: the attributions miss f(input) - f({name}) by {three_places(error)}: {steps} steps are too few for this path")
        flat = 0
        for i in range(n):
            change = slopes[i] * point[i]
            if (change if change >= 0.0 else -change) < 0.01 and (credits[i] if credits[i] >= 0.0 else -credits[i]) >= 0.05:
                table.mark(i, 2, "target")
                table.mark(i, column + 1, "target")
                flat += 1
        miss = plain - gap if plain >= gap else gap - plain
        if c == 0 and flat == 0 and miss > 0.01 * (gap if gap >= 0.0 else -gap) + 1e-9:
            t.note(f"Gradient times input adds up to something else than f(input) - f({name}): it carries no such guarantee")
        if flat > 0:
            t.note(f"The model is saturated at the input: the gradient is almost flat there, so gradient times input gives {flat} of the {n} features almost no credit, though the path shows the output climbing as they move")
