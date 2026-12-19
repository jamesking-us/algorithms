"""Model merging and task vectors: combine two fine-tuned copies of one model by doing arithmetic on their weights.

A small network with two outputs ("heads", one per task) is first trained on a general task: the base. One copy
is fine-tuned on task A, which trains head A and the shared hidden layer; another copy on task B. A task vector is
what fine-tuning added: fine-tuned weights minus base weights. Merging adds both task vectors to the base, scaled
by one number; scaling by one half is the plain average of the two copies. Without a shared base there are no task
vectors, and the plain average of two separately trained networks is tried instead.
"""

from algoviz import Prng, TracedPlane, Tracer, fmath


def label(rule: str, x: float, y: float) -> int:
    """The tasks: which points of the square from -1 to 1 are class 1."""
    if rule == "band":
        return 1 if -0.4 < x < 0.4 else 0
    if rule == "stripe":
        return 1 if -0.4 < y < 0.4 else 0
    if rule == "circle":
        return 1 if x * x + y * y < 0.45 else 0
    if rule == "cross":
        return 1 if x * y > 0.0 else 0
    return 1 if x > -0.2 and y > -0.2 else 0  # "corner"


def make_points(prng: Prng, count: int) -> list[list[float]]:
    points = []
    for _ in range(count):
        x = prng.next_double() * 2.0 - 1.0
        y = prng.next_double() * 2.0 - 1.0
        points.append([x, y])
    return points


class Model:
    """Two inputs, `hidden` tanh neurons, two sigmoid outputs. All the weights are kept in one flat list, in order:
    the hidden weights (from x, from y) for each neuron, the hidden biases, head 0's weights, head 1's weights, and
    the two head biases. Merging is arithmetic on such lists."""

    def __init__(self, hidden: int, weights: list[float]) -> None:
        self.hidden = hidden
        self.weights = weights

    def head_weight(self, head: int, j: int) -> int:
        """Where the weight from hidden neuron j to a head is kept."""
        return 3 * self.hidden + head * self.hidden + j

    def head_bias(self, head: int) -> int:
        return 5 * self.hidden + head

    def hidden_outputs(self, x: float, y: float) -> list[float]:
        w = self.weights
        return [fmath.tanh(w[2 * self.hidden + j] + w[2 * j] * x + w[2 * j + 1] * y) for j in range(self.hidden)]

    def output(self, head: int, x: float, y: float) -> float:
        """The probability a head gives to class 1."""
        values = self.hidden_outputs(x, y)
        total = self.weights[self.head_bias(head)]
        for j in range(self.hidden):
            total += self.weights[self.head_weight(head, j)] * values[j]
        return fmath.sigmoid(total)


def random_model(hidden: int, scale: float, prng: Prng) -> Model:
    """Weights drawn evenly from -scale to scale, biases at zero."""
    weights = [0.0] * (5 * hidden + 2)
    for k in range(2 * hidden):
        weights[k] = (prng.next_double() * 2.0 - 1.0) * scale
    for k in range(3 * hidden, 5 * hidden):
        weights[k] = (prng.next_double() * 2.0 - 1.0) * scale
    return Model(hidden, weights)


def trained(model: Model, points: list[list[float]], rules: list[str], heads: list[int], epochs: int,
            rate: float) -> Model:
    """A copy trained by full-batch gradient descent on the cross-entropy of the heads listed. A head not listed is
    not trained, but it still sees the hidden layer change under it."""
    copy = Model(model.hidden, list(model.weights))
    h = copy.hidden
    w = copy.weights
    for _ in range(epochs):
        slopes = [0.0] * len(w)
        for x, y in points:
            values = copy.hidden_outputs(x, y)
            back = [0.0] * h
            for head in heads:
                total = w[copy.head_bias(head)]
                for j in range(h):
                    total += w[copy.head_weight(head, j)] * values[j]
                error = fmath.sigmoid(total) - label(rules[head], x, y)
                slopes[copy.head_bias(head)] += error
                for j in range(h):
                    slopes[copy.head_weight(head, j)] += error * values[j]
                    back[j] += error * w[copy.head_weight(head, j)]
            for j in range(h):
                signal = back[j] * (1.0 - values[j] * values[j])
                slopes[2 * j] += signal * x
                slopes[2 * j + 1] += signal * y
                slopes[2 * h + j] += signal
        for k in range(len(w)):
            w[k] -= rate * slopes[k] / len(points)
    return copy


def accuracy(model: Model, head: int, rule: str, points: list[list[float]]) -> int:
    right = 0
    for x, y in points:
        if (model.output(head, x, y) >= 0.5) == (label(rule, x, y) == 1):
            right += 1
    return 100 * right // len(points)


def combined(base: Model, a: Model, b: Model, scale: float) -> Model:
    """base + scale · ((a - base) + (b - base)): both task vectors added to the base."""
    weights = []
    for k in range(len(base.weights)):
        weights.append(base.weights[k] + scale * ((a.weights[k] - base.weights[k]) + (b.weights[k] - base.weights[k])))
    return Model(base.hidden, weights)


def averaged(a: Model, b: Model) -> Model:
    return Model(a.hidden, [(a.weights[k] + b.weights[k]) / 2.0 for k in range(len(a.weights))])


def square_root(x: float) -> float:
    """Newton's method for the square root: the same steps in every language."""
    if x <= 0.0:
        return 0.0
    guess = x if x > 1.0 else 1.0
    for _ in range(80):
        better = 0.5 * (guess + x / guess)
        if better >= guess:
            break
        guess = better
    return guess


def two_places(x: float) -> str:
    """A non-negative number as text with two decimals, the same in every language."""
    hundredths = int(x * 100.0 + 0.5)
    return f"{hundredths // 100}.{hundredths // 10 % 10}{hundredths % 10}"


def cosine(base: Model, a: Model, b: Model) -> float:
    """The cosine of the angle between the two task vectors: 0 when they change unrelated weights."""
    dot = 0.0
    length_a = 0.0
    length_b = 0.0
    for k in range(len(base.weights)):
        da = a.weights[k] - base.weights[k]
        db = b.weights[k] - base.weights[k]
        dot += da * db
        length_a += da * da
        length_b += db * db
    if length_a == 0.0 or length_b == 0.0:
        return 0.0
    return dot / (square_root(length_a) * square_root(length_b))


class Board:
    """The table of models and the two planes, each showing one head's output over the square."""

    def __init__(self, t: Tracer, rows: list[str], tasks: list[str], training: list[list[float]], test: list[list[float]],
                 spec: dict) -> None:
        self.tasks = tasks
        self.test = test
        self.table = t.table("models", rows, [f"task A ({tasks[0]}) %", f"task B ({tasks[1]}) %"])
        self.planes: list[TracedPlane] = []
        for head in range(2):
            plane = t.plane(f"task {'AB'[head]}: {tasks[head]}", spec)
            for x, y in training:
                plane.group(plane.add(x, y), label(tasks[head], x, y))
            self.planes.append(plane)

    def show(self, model: Model, row: int) -> list[int]:
        """Draw both heads' outputs and fill the model's row with its test accuracy on each task."""
        scores = []
        for head in range(2):
            self.planes[head].set_field(21, 21, lambda x, y: model.output(head, x, y), False, 0.0, 1.0)
            score = accuracy(model, head, self.tasks[head], self.test)
            self.table.set(row, head, score)
            scores.append(score)
        return scores


def run(input: dict, t: Tracer) -> None:
    prng = Prng(input["seed"])
    training = make_points(prng, input["train"])
    test = make_points(prng, input["test"])
    hidden = input["hidden"]
    scale = input["scale"]
    rate = input["rate"]
    general = input["pretrain"]
    tasks = input["tasks"]
    shared = input["shared_base"]
    t.legend("done", "Merged model")
    t.legend("rejected", "Merge failed")

    if not shared:
        rows = ["start 1, general", "start 2, general", "1 tuned on A", "2 tuned on B", "average"]
        board = Board(t, rows, tasks, training, test, input["plane"])
        first = trained(random_model(hidden, scale, prng), training, general, [0, 1], input["pretrain_epochs"], rate)
        board.show(first, 0)
        second = trained(random_model(hidden, scale, prng), training, general, [0, 1], input["pretrain_epochs"], rate)
        board.show(second, 1)
        t.note(f"Two networks trained on the same general task ({general[0]} and {general[1]}) from different random starts")
        tuned_a = trained(first, training, tasks, [0], input["tune_epochs"], rate)
        best_a = board.show(tuned_a, 2)[0]
        tuned_b = trained(second, training, tasks, [1], input["tune_epochs"], rate)
        best_b = board.show(tuned_b, 3)[1]
        merged = board.show(averaged(tuned_a, tuned_b), 4)
        if merged[0] < best_a - 10:
            board.table.mark(4, 0, "rejected")
        if merged[1] < best_b - 10:
            board.table.mark(4, 1, "rejected")
        t.note(f"Averaging their weights gives {merged[0]}% on task A and {merged[1]}% on task B, against {best_a}% and {best_b}% for the two tuned networks: hidden neuron 3 of one network has nothing to do with neuron 3 of the other, so their average is neither")
        return

    rows = ["base", "tuned on A", "tuned on B", "average", "task arithmetic"]
    board = Board(t, rows, tasks, training, test, input["plane"])
    base = trained(random_model(hidden, scale, prng), training, general, [0, 1], input["pretrain_epochs"], rate)
    board.show(base, 0)
    t.note(f"The base: both heads trained on a general task ({general[0]} and {general[1]}) for {input['pretrain_epochs']} epochs")
    tuned_a = trained(base, training, tasks, [0], input["tune_epochs"], rate)
    best_a = board.show(tuned_a, 1)[0]
    t.note(f"A copy fine-tuned on task A only ({tasks[0]}): {best_a}% on it")
    tuned_b = trained(base, training, tasks, [1], input["tune_epochs"], rate)
    best_b = board.show(tuned_b, 2)[1]
    t.note(f"Another copy fine-tuned on task B only ({tasks[1]}): {best_b}% on it")
    t.set("cosine of task vectors", cosine(base, tuned_a, tuned_b))

    chart = t.plot("scaled task vectors", ["task A", "task B"], "scale", "test accuracy %", y_range=(0, 100))
    chart.reference("tuned on A", best_a)
    chart.reference("tuned on B", best_b)
    # The scale is chosen by accuracy on the training points; the test points are kept for judging the result.
    chosen = 0.0
    chosen_fit = -1
    for scaling in input["scales"]:
        model = combined(base, tuned_a, tuned_b, scaling)
        chart.add("task A", scaling, accuracy(model, 0, tasks[0], test))
        chart.add("task B", scaling, accuracy(model, 1, tasks[1], test))
        fit = accuracy(model, 0, tasks[0], training) + accuracy(model, 1, tasks[1], training)
        if fit > chosen_fit:
            chosen_fit = fit
            chosen = scaling
    average = board.show(combined(base, tuned_a, tuned_b, 0.5), 3)
    t.note(f"The average of the two copies is the base plus half of each task vector: {average[0]}% and {average[1]}%")
    t.set("chosen scale", chosen)
    merged = board.show(combined(base, tuned_a, tuned_b, chosen), 4)
    worst = min(merged[0] - best_a, merged[1] - best_b)
    for head in range(2):
        board.table.mark(4, head, "done" if worst >= -5 else "rejected")
    if worst >= -5:
        t.note(f"Base + {two_places(chosen)} x (both task vectors), the scale picked on the training points: {merged[0]}% and {merged[1]}%, within 5 points of each fine-tuned copy on its own task, in one set of weights")
    else:
        t.note(f"Base + {two_places(chosen)} x (both task vectors): {merged[0]}% and {merged[1]}%. Both tasks pull on the same hidden neurons, and the merge costs up to {-worst} points against the fine-tuned copies")
