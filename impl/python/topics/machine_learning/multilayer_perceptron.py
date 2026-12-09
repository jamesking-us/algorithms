"""A multilayer perceptron trained by backpropagation: forward pass, error, backward pass, update."""

from algoviz import Prng, TracedNet, TracedPlane, TracedPlot, Tracer, fmath


class Network:
    """Two inputs, one hidden layer of tanh neurons and a single sigmoid output."""

    def __init__(self, hidden: int, prng: Prng) -> None:
        # Start from random weights between -2 and 2: equal weights would stay equal for ever.
        # hidden_weights[j][i] connects input i to hidden neuron j.
        self.hidden_weights = []
        self.hidden_biases = []
        for _ in range(hidden):
            first = prng.next_double() * 4.0 - 2.0
            second = prng.next_double() * 4.0 - 2.0
            self.hidden_weights.append([first, second])
            self.hidden_biases.append(prng.next_double() * 4.0 - 2.0)
        self.output_weights = [prng.next_double() * 4.0 - 2.0 for _ in range(hidden)]
        self.output_bias = prng.next_double() * 4.0 - 2.0

    def hidden_outputs(self, x: float, y: float) -> list[float]:
        """What each hidden neuron outputs for one input: tanh of its weighted sum."""
        outputs = []
        for weights, bias in zip(self.hidden_weights, self.hidden_biases):
            outputs.append(fmath.tanh(bias + weights[0] * x + weights[1] * y))
        return outputs

    def output(self, hidden: list[float]) -> float:
        """The network's answer, between 0 and 1: the sigmoid of the output neuron's weighted sum."""
        total = self.output_bias
        for weight, value in zip(self.output_weights, hidden):
            total += weight * value
        return fmath.sigmoid(total)

    def predict(self, x: float, y: float) -> float:
        return self.output(self.hidden_outputs(x, y))

    def train(self, x: float, y: float, target: float, rate: float, view: TracedNet) -> None:
        """One step of gradient descent on one example."""
        # Forward pass: compute the output, layer by layer.
        view.clear()
        view.activate(0, [x, y])
        hidden = self.hidden_outputs(x, y)
        view.activate(1, hidden)
        output = self.output(hidden)
        view.activate(2, [output])

        # Backward pass. With a sigmoid output and cross-entropy loss, the output's error is just this.
        output_error = output - target
        view.error(2, [output_error])
        # Each hidden neuron is blamed in proportion to its weight, scaled by the slope of tanh.
        hidden_errors = []
        for weight, value in zip(self.output_weights, hidden):
            hidden_errors.append(output_error * weight * (1.0 - value * value))
        view.error(1, hidden_errors)

        # Update: move every weight against its share of the error.
        for j in range(len(hidden)):
            self.output_weights[j] -= rate * output_error * hidden[j]
        self.output_bias -= rate * output_error
        view.set_weights(2, [self.output_weights], [self.output_bias])
        for j in range(len(hidden)):
            self.hidden_weights[j][0] -= rate * hidden_errors[j] * x
            self.hidden_weights[j][1] -= rate * hidden_errors[j] * y
            self.hidden_biases[j] -= rate * hidden_errors[j]
        view.set_weights(1, self.hidden_weights, self.hidden_biases)


def loss(network: Network, examples: list[list[float]]) -> float:
    """Mean cross-entropy: small when confident and right, large when confident and wrong."""
    total = 0.0
    for x, y, target in examples:
        output = network.predict(x, y)
        output = min(max(output, 1e-12), 1.0 - 1e-12)  # keep the logarithm finite when the network is certain
        if target == 1:
            total -= fmath.log(output)
        else:
            total -= fmath.log(1.0 - output)
    return total / len(examples)


def report(
    network: Network, examples: list[list[float]], epoch: int,
    t: Tracer, view: TracedNet, surface: TracedPlane, chart: TracedPlot,
) -> None:
    """Show where training has got to: the weights, the loss, and the output for every possible input."""
    t.set("epoch", epoch)
    view.set_weights(1, network.hidden_weights, network.hidden_biases)
    view.set_weights(2, [network.output_weights], [network.output_bias])
    surface.set_field(25, 25, network.predict)
    chart.add("loss", epoch, loss(network, examples))


def train(
    network: Network, examples: list[list[float]], epochs: int, rate: float, every: int,
    t: Tracer, view: TracedNet, surface: TracedPlane, chart: TracedPlot,
) -> None:
    """Train for a number of epochs. Every step of the first is shown, then a report every few epochs."""
    report(network, examples, 0, t, view, surface, chart)
    for epoch in range(1, epochs + 1):
        for x, y, target in examples:
            network.train(x, y, target, rate, view)
        if epoch == 1:
            t.note("Later epochs repeat exactly these steps. From here on only the results are shown")
            view.clear()
            t.pause()  # training goes on, but its steps are no longer recorded
        if epoch % every == 0 or epoch == epochs:
            t.resume()
            report(network, examples, epoch, t, view, surface, chart)
            t.pause()
    t.resume()


def run(input: dict, t: Tracer) -> None:
    examples = input["examples"]
    hidden = input["hidden"]
    network = Network(hidden, Prng(input["seed"]))
    view = t.net("network", [2, hidden, 1], ["x", "y"], ["class"])
    surface = t.plane("output", input["plane"])
    points = []
    for x, y, target in examples:
        point = surface.add(x, y)
        surface.group(point, int(target))
        points.append(point)
    chart = t.plot("loss", ["loss"], "epoch", "loss")
    train(network, examples, input["epochs"], input["rate"], input["every"], t, view, surface, chart)

    # Ask the trained network about each example in turn.
    for k in range(len(examples)):
        x, y, target = examples[k]
        view.clear()
        view.activate(0, [x, y])
        hidden_values = network.hidden_outputs(x, y)
        view.activate(1, hidden_values)
        output = network.output(hidden_values)
        view.activate(2, [output])
        surface.mark(points[k], "done" if (output >= 0.5) == (target == 1) else "rejected")
