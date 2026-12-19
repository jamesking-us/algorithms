"""Adversarial examples: a small, well-aimed change to an input that flips a classifier's answer.

A classifier is trained here on generated points (logistic regression, or a network with one hidden layer).
Then one correctly classified point is moved by the fast gradient sign method: every coordinate changes by
the same small amount, up or down according to the sign of the slope of the loss with respect to that
coordinate. Steps of growing size are tried until the answer flips, and random steps of that size are
tried for comparison.
"""

from algoviz import Prng, TracedGrid, TracedPlane, TracedPlot, Tracer, fmath


def make_data(prng: Prng, spec: dict, dim: int) -> tuple[list[list[float]], list[int]]:
    """The training points and their classes (0 or 1).

    "blobs": the classes alternate; class 1 is centred at +shift in every coordinate and class 0 at -shift,
    with Gaussian noise of the given spread. "ring": points spread evenly over a square; class 1 inside a circle.
    """
    points = []
    labels = []
    for k in range(spec["count"]):
        if spec["kind"] == "ring":
            x = 2.0 * prng.next_double() - 1.0
            y = 2.0 * prng.next_double() - 1.0
            points.append([x, y])
            labels.append(1 if x * x + y * y < spec["radius"] * spec["radius"] else 0)
        else:
            label = k % 2
            centre = spec["shift"] if label == 1 else -spec["shift"]
            point = []
            for _ in range(dim):
                bump = prng.next_gaussian()
                point.append(centre + spec["spread"] * bump)
            points.append(point)
            labels.append(label)
    return points, labels


def log_sigmoid(x: float) -> float:
    """log(sigmoid(x)), arranged so that neither tail overflows."""
    if x >= 0.0:
        return -fmath.log(1.0 + fmath.exp(-x))
    return x - fmath.log(1.0 + fmath.exp(x))


class Logistic:
    """Logistic regression: score = w·x + b, and the probability of class 1 is sigmoid(score)."""

    def __init__(self, dim: int) -> None:
        self.weights = [0.0] * dim
        self.bias = 0.0

    def score(self, x: list[float]) -> float:
        total = self.bias
        for i in range(len(x)):
            total += self.weights[i] * x[i]
        return total

    def input_slope(self, x: list[float], label: int) -> list[float]:
        """The slope of the loss with respect to each coordinate of the input: (p - label)·w."""
        error = fmath.sigmoid(self.score(x)) - label
        return [error * w for w in self.weights]

    def step(self, points: list[list[float]], labels: list[int], rate: float) -> None:
        """One step of gradient descent on the mean loss over all the points."""
        slope = [0.0] * len(self.weights)
        bias_slope = 0.0
        for k in range(len(points)):
            error = fmath.sigmoid(self.score(points[k])) - labels[k]
            for i in range(len(slope)):
                slope[i] += error * points[k][i]
            bias_slope += error
        count = len(points)
        for i in range(len(slope)):
            self.weights[i] -= rate * slope[i] / count
        self.bias -= rate * bias_slope / count


class Network:
    """One hidden layer of tanh units: score = v·tanh(W·x + c) + b."""

    def __init__(self, dim: int, hidden: int, prng: Prng) -> None:
        self.w = [[prng.next_gaussian() for _ in range(dim)] for _ in range(hidden)]
        self.c = [0.0] * hidden
        self.v = [prng.next_gaussian() * 0.5 for _ in range(hidden)]
        self.bias = 0.0

    def hidden(self, x: list[float]) -> list[float]:
        values = []
        for j in range(len(self.c)):
            total = self.c[j]
            for i in range(len(x)):
                total += self.w[j][i] * x[i]
            values.append(fmath.tanh(total))
        return values

    def score(self, x: list[float]) -> float:
        h = self.hidden(x)
        total = self.bias
        for j in range(len(h)):
            total += self.v[j] * h[j]
        return total

    def input_slope(self, x: list[float], label: int) -> list[float]:
        """Backpropagation carried one step further than training needs: down to the input itself."""
        h = self.hidden(x)
        total = self.bias
        for j in range(len(h)):
            total += self.v[j] * h[j]
        error = fmath.sigmoid(total) - label
        slope = [0.0] * len(x)
        for j in range(len(h)):
            back = error * self.v[j] * (1.0 - h[j] * h[j])
            for i in range(len(x)):
                slope[i] += back * self.w[j][i]
        return slope

    def step(self, points: list[list[float]], labels: list[int], rate: float) -> None:
        """One step of gradient descent on the mean loss over all the points."""
        hidden = len(self.c)
        dim = len(points[0])
        w_slope = [[0.0] * dim for _ in range(hidden)]
        c_slope = [0.0] * hidden
        v_slope = [0.0] * hidden
        bias_slope = 0.0
        for k in range(len(points)):
            h = self.hidden(points[k])
            total = self.bias
            for j in range(hidden):
                total += self.v[j] * h[j]
            error = fmath.sigmoid(total) - labels[k]
            bias_slope += error
            for j in range(hidden):
                v_slope[j] += error * h[j]
                back = error * self.v[j] * (1.0 - h[j] * h[j])
                c_slope[j] += back
                for i in range(dim):
                    w_slope[j][i] += back * points[k][i]
        count = len(points)
        for j in range(hidden):
            self.v[j] -= rate * v_slope[j] / count
            self.c[j] -= rate * c_slope[j] / count
            for i in range(dim):
                self.w[j][i] -= rate * w_slope[j][i] / count
        self.bias -= rate * bias_slope / count


def mean_loss(model, points: list[list[float]], labels: list[int]) -> float:
    """The mean of -log(probability given to the true class)."""
    total = 0.0
    for k in range(len(points)):
        score = model.score(points[k])
        total -= log_sigmoid(score) if labels[k] == 1 else log_sigmoid(-score)
    return total / len(points)


def predicts(model, x: list[float]) -> int:
    return 1 if model.score(x) > 0.0 else 0


def true_class_percent(model, x: list[float], label: int) -> int:
    """The probability the model gives to the point's true class, as a whole percentage."""
    score = model.score(x)
    return int(fmath.sigmoid(score if label == 1 else -score) * 100.0 + 0.5)


def pick_point(model, points: list[list[float]], labels: list[int], rule: str) -> int:
    """A correctly classified point: the one nearest the boundary, the surest one, or the one in the middle.

    Points are ranked by how far their score is from 0, ties going to the earlier point. Returns -1 if the
    model gets every point wrong.
    """
    ranked = []
    for k in range(len(points)):
        if predicts(model, points[k]) == labels[k]:
            ranked.append(k)
    for a in range(1, len(ranked)):
        b = a
        while b > 0 and abs(model.score(points[ranked[b]])) < abs(model.score(points[ranked[b - 1]])):
            ranked[b], ranked[b - 1] = ranked[b - 1], ranked[b]
            b -= 1
    if len(ranked) == 0:
        return -1
    if rule == "nearest":
        return ranked[0]
    if rule == "surest":
        return ranked[len(ranked) - 1]
    return ranked[len(ranked) // 2]


def sign(x: float) -> float:
    return 1.0 if x > 0.0 else -1.0 if x < 0.0 else 0.0


def moved(x: list[float], directions: list[float], size: float) -> list[float]:
    """The point with every coordinate changed by `size` in its given direction (+1, -1 or 0)."""
    return [x[i] + size * directions[i] for i in range(len(x))]


def random_signs(prng: Prng, dim: int) -> list[float]:
    """Up or down for each coordinate, by coin flip."""
    signs = []
    for _ in range(dim):
        signs.append(1.0 if prng.next_int(2) == 1 else -1.0)
    return signs


def boundary_line(model: Logistic, plane: TracedPlane) -> list[tuple[float, float]]:
    """Where the line w·x + b = 0 crosses the edges of the picture: two points, unless it misses the picture."""
    wx = model.weights[0]
    wy = model.weights[1]
    ends = []
    if wy != 0.0:
        for x in (plane.x_min(), plane.x_max()):
            y = -(model.bias + wx * x) / wy
            if plane.y_min() <= y <= plane.y_max():
                ends.append((x, y))
    if wx != 0.0:
        for y in (plane.y_min(), plane.y_max()):
            x = -(model.bias + wy * y) / wx
            if plane.x_min() < x < plane.x_max():
                ends.append((x, y))
    return ends[:2]


def hundredths(x: float) -> int:
    """A value in hundredths, rounded half away from zero, so that it can be drawn as a bar."""
    scaled = x * 100.0
    return int(scaled + 0.5) if scaled >= 0.0 else -int(-scaled + 0.5)


def attack_row(table: TracedGrid, label: str, size: float, percent: int, flipped: bool) -> None:
    row = table.add_row(label)
    table.set_real(row, 0, size)
    table.set(row, 1, percent)
    table.set_text(row, 2, "yes" if flipped else "no")
    if flipped:
        table.mark(row, 2, "target")


def run(input: dict, t: Tracer) -> None:
    dim = input["dim"]
    prng = Prng(input["seed"])
    points, labels = make_data(prng, input["data"], dim)
    model = Network(dim, input["hidden"], prng) if input["model"] == "network" else Logistic(dim)
    t.legend("target", "Flipped")
    t.legend("pivot", "The point attacked")
    t.legend("done", "Gradient-sign step")
    t.legend("visited", "Random step")

    flat = dim == 2  # two inputs can be drawn as a picture; more are drawn as bars
    plane = None
    dots = []
    if flat:
        plane = t.plane("points", input["plane"])
        for k in range(len(points)):
            dots.append(plane.add(points[k][0], points[k][1], None, "diamond" if labels[k] == 1 else "dot"))
    chart = t.plot("loss", ["loss"], "epoch", "training loss")
    chart.add("loss", 0, mean_loss(model, points, labels))
    for epoch in range(1, input["epochs"] + 1):
        model.step(points, labels, input["rate"])
        if epoch % input["every"] == 0 or epoch == input["epochs"]:
            chart.add("loss", epoch, mean_loss(model, points, labels))
    right = 0
    for k in range(len(points)):
        if predicts(model, points[k]) == labels[k]:
            right += 1
    t.set("training accuracy %", int(right * 100.0 / len(points) + 0.5))
    if flat:
        plane.set_field(33, 33, lambda x, y: fmath.sigmoid(model.score([x, y])))
        if input["model"] != "network":
            ends = boundary_line(model, plane)
            if len(ends) == 2:
                plane.path("boundary", ends)

    target = pick_point(model, points, labels, input["pick"])
    if target < 0:
        t.note("The classifier gets every point wrong: there is no correct answer to flip")
        return
    x = points[target]
    label = labels[target]
    slope = model.input_slope(x, label)
    directions = [sign(g) for g in slope]
    table = t.table("attack", [], ["step size", "true class %", "flipped"])
    before = true_class_percent(model, x, label)
    t.set("true class % before", before)
    if flat:
        plane.mark(dots[target], "pivot")
        t.note(f"The point attacked is a class {label} point the classifier gives {before}% to; the loss rises fastest along the gradient's signs")
    else:
        inputs = t.array("input x 100", [hundredths(v) for v in x])
        t.note(f"A class {label} point with {dim} inputs, given {before}%; each bar is one input, in hundredths")

    # Try steps of growing size along the signs of the gradient until the answer flips.
    found = 0.0
    found_hundredths = 0  # the step size as a whole number of hundredths, for the notes
    mark = -1
    for step in input["sizes"]:
        size = step / 100.0
        there = moved(x, directions, size)
        flipped = predicts(model, there) != label
        attack_row(table, "sign step", size, true_class_percent(model, there, label), flipped)
        if flat:
            if mark < 0:
                mark = plane.add(there[0], there[1], "moved", "diamond" if label == 1 else "dot")
            else:
                plane.move(mark, there[0], there[1])
            plane.path("sign step", [(x[0], x[1]), (there[0], there[1])], False, "done")
        if flipped:
            found = size
            found_hundredths = step
            if flat:
                plane.mark(mark, "target")
            break
    if found_hundredths == 0:
        t.note("None of these step sizes flips the answer: this point is too far from the boundary for them")
        return
    t.set("smallest step that flips", found)

    if not flat:
        # Change the inputs one at a time and watch the score: every change pushes it the same way.
        walk = t.plot("score", ["sign step", "random step"], "inputs changed", "score (below 0 is class 0)")
        current = list(x)
        walk.add("sign step", 0, model.score(current))
        for i in range(dim):
            current[i] = x[i] + found * directions[i]
            inputs.set(i, hundredths(current[i]))
            walk.add("sign step", i + 1, model.score(current))

    tries = input["random"]
    flips = 0
    for k in range(tries):
        signs = random_signs(prng, dim)
        there = moved(x, signs, found)
        flipped = predicts(model, there) != label
        if flipped:
            flips += 1
        if flat:
            attack_row(table, f"random {k + 1}", found, true_class_percent(model, there, label), flipped)
            plane.path(f"random {k + 1}", [(x[0], x[1]), (there[0], there[1])], False, "visited")
        elif k == 0:
            current = list(x)
            walk.add("random step", 0, model.score(current))
            for i in range(dim):
                current[i] = there[i]
                walk.add("random step", i + 1, model.score(current))
    if tries > 0:
        t.set("random steps tried", tries)
        t.set("random steps that flipped", flips)
    if not flat and tries > 0:
        t.note(f"Each input moved by {found_hundredths} hundredths; all {dim} changes push the score the same way and add up. Of {tries} random steps of the same size, {flips} flipped the answer")
    elif not flat:
        t.note(f"Each input moved by {found_hundredths} hundredths; all {dim} changes push the score the same way and add up")
    elif tries > 0 and flips == 0:
        t.note(f"None of {tries} random steps of the same size flips the answer, though with only two coordinates about one in four would by chance")
    elif tries > 0:
        t.note(f"{tries - flips} of {tries} random steps of the same size leave the answer alone; with only two coordinates, one random choice of signs in four is the gradient's own")
    else:
        t.note(f"A step of {found_hundredths} hundredths per coordinate is enough to carry the point across the boundary")
