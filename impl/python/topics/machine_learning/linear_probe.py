"""Linear probe: train a logistic regression on a layer's activations to see what can be read from them with a straight cut.

The network is small and fixed: its weights are the input. Random points are run through it, the activations
of each hidden layer are kept, and a probe (one weight per unit and a bias) is trained at each layer to
predict a property of the point. Accuracy is measured on points the probe never saw. The same probe is then
trained on shuffled labels: whatever it scores there, it scores by memorising.
"""

from algoviz import Prng, TracedGrid, TracedPlane, TracedPlot, Tracer, fmath


READABLE = 90  # held-out accuracy, in percent, from which a property counts as read by the probe


class Network:
    """Fully connected layers: each hidden layer is a ReLU of weights · (the layer before) + biases, and the
    output layer is the same sum without the ReLU."""

    def __init__(self, layers: list[dict]) -> None:
        self.weights = [layer["weights"] for layer in layers]
        self.biases = [layer["biases"] for layer in layers]

    def activations(self, point: list[float]) -> list[list[float]]:
        """The values of every layer for one input point: the hidden layers in order, then the output."""
        result = []
        values = point
        last = len(self.weights) - 1
        for k in range(len(self.weights)):
            layer = []
            for j in range(len(self.weights[k])):
                total = self.biases[k][j]
                for i in range(len(values)):
                    total += self.weights[k][j][i] * values[i]
                layer.append(total if k == last or total > 0.0 else 0.0)
            result.append(layer)
            values = layer
        return result


def has_property(kind: str, point: list[float]) -> bool:
    """The property the probe is asked to predict. Each is a fact about the input point alone."""
    x = point[0]
    y = point[1]
    if kind == "same sign":
        return x * y > 0.0
    if kind == "right half":
        return x > 0.0
    if kind == "checkerboard":
        # Squares half a unit wide, alternately in and out.
        column = int((x + 1.0) * 2.0)
        row = int((y + 1.0) * 2.0)
        return (column + row) % 2 == 0
    return x + y > 0.0  # "upper right"


def log_sigmoid(x: float) -> float:
    """log(sigmoid(x)), arranged so that neither tail overflows."""
    if x >= 0.0:
        return -fmath.log(1.0 + fmath.exp(-x))
    return x - fmath.log(1.0 + fmath.exp(x))


class Probe:
    """Logistic regression: a weight for each unit of the layer, and a bias."""

    def __init__(self, width: int) -> None:
        self.weights = [0.0] * width
        self.bias = 0.0

    def score(self, activation: list[float]) -> float:
        total = self.bias
        for i in range(len(self.weights)):
            total += self.weights[i] * activation[i]
        return total

    def predicts(self, activation: list[float]) -> bool:
        return self.score(activation) > 0.0

    def loss(self, activations: list[list[float]], labels: list[bool]) -> float:
        """The mean of -log(probability given to the true label)."""
        total = 0.0
        for k in range(len(labels)):
            score = self.score(activations[k])
            total -= log_sigmoid(score) if labels[k] else log_sigmoid(-score)
        return total / len(labels)

    def step(self, activations: list[list[float]], labels: list[bool], rate: float) -> None:
        """One step of gradient descent on the loss over all the training points."""
        slope = [0.0] * len(self.weights)
        bias_slope = 0.0
        for k in range(len(labels)):
            error = fmath.sigmoid(self.score(activations[k])) - (1.0 if labels[k] else 0.0)
            for i in range(len(slope)):
                slope[i] += error * activations[k][i]
            bias_slope += error
        count = len(labels)
        for i in range(len(slope)):
            self.weights[i] -= rate * slope[i] / count
        self.bias -= rate * bias_slope / count

    def accuracy(self, activations: list[list[float]], labels: list[bool]) -> float:
        right = 0
        for k in range(len(labels)):
            if self.predicts(activations[k]) == labels[k]:
                right += 1
        return right / len(labels)


def train(probe: Probe, activations: list[list[float]], labels: list[bool], rate: float, epochs: int, every: int,
          chart: TracedPlot, name: str) -> None:
    """Fit the probe, adding its loss to the chart every `every` epochs."""
    chart.add(name, 0, probe.loss(activations, labels))
    for epoch in range(1, epochs + 1):
        probe.step(activations, labels, rate)
        if epoch % every == 0 or epoch == epochs:
            chart.add(name, epoch, probe.loss(activations, labels))


def percent(share: float) -> int:
    """A share as a whole percentage, rounded half away from zero."""
    scaled = share * 100.0
    return int(scaled + 0.5) if scaled >= 0.0 else -int(-scaled + 0.5)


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


def cosine(a: list[float], b: list[float]) -> float:
    """The cosine of the angle between two directions; 0 if either has no length."""
    dot = 0.0
    a_square = 0.0
    b_square = 0.0
    for i in range(len(a)):
        dot += a[i] * b[i]
        a_square += a[i] * a[i]
        b_square += b[i] * b[i]
    length = square_root(a_square) * square_root(b_square)
    return dot / length if length > 0.0 else 0.0


def make_points(prng: Prng, count: int) -> list[list[float]]:
    """Points spread evenly over the square from -1 to 1."""
    points = []
    for _ in range(count):
        x = 2.0 * prng.next_double() - 1.0
        y = 2.0 * prng.next_double() - 1.0
        points.append([x, y])
    return points


def shuffled(labels: list[bool], prng: Prng) -> list[bool]:
    """The same labels dealt out to the points at random: the control task."""
    copy = list(labels)
    prng.shuffle(copy)
    return copy


def show_mistakes(probe: Probe, activations: list[list[float]], labels: list[bool], plane: TracedPlane,
                  dots: list[int]) -> None:
    """Mark the held-out points this probe gets wrong, and clear the marks of the probe before."""
    wrong = []
    for k in range(len(dots)):
        if probe.predicts(activations[k]) != labels[k]:
            wrong.append(dots[k])
    plane.mark_all(dots, "idle")
    if len(wrong) > 0:
        plane.mark_all(wrong, "target")


def run(input: dict, t: Tracer) -> None:
    network = Network(input["layers"])
    kind = input["property"]
    prng = Prng(input["seed"])
    train_points = make_points(prng, input["train"])
    test_points = make_points(prng, input["held_out"])
    train_labels = [has_property(kind, p) for p in train_points]
    test_labels = [has_property(kind, p) for p in test_points]
    control_train = shuffled(train_labels, prng)
    control_test = shuffled(test_labels, prng)
    train_activations = [network.activations(p) for p in train_points]
    test_activations = [network.activations(p) for p in test_points]
    t.legend("target", "Probe wrong")
    t.legend("done", "Read by the probe")

    depth = len(input["layers"])
    sizes = [2] + [len(layer["biases"]) for layer in input["layers"]]
    net = t.net("network", sizes, ["x", "y"], input["outputs"])
    for k in range(depth):
        net.set_weights(k + 1, network.weights[k], network.biases[k])
    net.activate(0, test_points[0])
    for k in range(depth):
        net.activate(k + 1, test_activations[0][k])
    plane = t.plane("held-out points", input["plane"])
    dots = []
    for k in range(len(test_points)):
        dots.append(plane.add(test_points[k][0], test_points[k][1], None, "diamond" if test_labels[k] else "dot"))
    t.set("property", kind)
    t.note(f"Diamonds have the property '{kind}', dots do not; the probes never train on these points")

    probed = input["probed"]
    names = [f"layer {layer}" for layer in probed]
    chart = t.plot("probe loss", names + [name + " shuffled" for name in names], "epoch", "loss on the training points")
    table = t.table("accuracy", names, ["train %", "held-out %", "shuffled train %", "shuffled held-out %"])
    held_out = []
    memorised = []
    overlap = 0
    compared = False  # whether the last probe could be compared with the output weights
    for row in range(len(probed)):
        layer = probed[row] - 1
        inputs = [a[layer] for a in train_activations]
        tests = [a[layer] for a in test_activations]

        probe = Probe(len(inputs[0]))
        train(probe, inputs, train_labels, input["rate"], input["epochs"], input["every"], chart, names[row])
        table.set(row, 0, percent(probe.accuracy(inputs, train_labels)))
        accuracy = percent(probe.accuracy(tests, test_labels))
        table.set(row, 1, accuracy)
        show_mistakes(probe, tests, test_labels, plane, dots)
        held_out.append(accuracy)
        if accuracy >= READABLE:
            table.mark(row, 1, "done")

        # The control: the same activations, the same number of each label, but no rule joining them.
        control = Probe(len(inputs[0]))
        train(control, inputs, control_train, input["rate"], input["epochs"], input["every"], chart, names[row] + " shuffled")
        fitted = percent(control.accuracy(inputs, control_train))
        table.set(row, 2, fitted)
        table.set(row, 3, percent(control.accuracy(tests, control_test)))
        memorised.append(fitted)

        if probed[row] == depth - 1 and len(network.weights[depth - 1]) == 1 and accuracy >= READABLE:
            # The output is a weighted sum of this layer: does it read along the direction the probe found?
            overlap = percent(cosine(probe.weights, network.weights[depth - 1][0]))
            compared = True

    best = 0
    worst = held_out[0]
    for row in range(len(probed)):
        if held_out[row] > held_out[best]:
            best = row
        if held_out[row] < worst:
            worst = held_out[row]
    if memorised[best] >= READABLE:
        t.note(f"The same probe fits {memorised[best]}% of shuffled labels on its training points: a high training accuracy proves nothing here")
    elif held_out[best] < READABLE:
        t.note(f"No probe here reads '{kind}' ({held_out[best]}% held out at best): a probe finds only what is laid out along a line")
    elif worst >= READABLE:
        t.note(f"'{kind}' can be read with a straight cut at every layer probed")
    else:
        t.note(f"'{kind}' can be read with a straight cut at {names[best]} ({held_out[best]}%); the other probes fall short")
    if compared:
        t.set("probe along output weights %", overlap)
        if -50 < overlap < 50:
            t.note(f"The output's weights are almost at right angles to the probe's ({overlap}%): readable here, but the output does not read along this direction")
        else:
            t.note(f"The output's weights run along the probe's direction ({overlap}%): the network computes its answer along it")
