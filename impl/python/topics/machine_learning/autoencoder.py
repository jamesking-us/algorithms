"""Autoencoder: a network trained to copy its input to its output through a narrow middle layer, so it must invent a short code."""

from algoviz import Prng, TracedNet, TracedPlane, TracedPlot, Tracer, fmath


class Autoencoder:
    """An encoder from n inputs to a code of 2 sigmoid neurons and a decoder from the code back to n sigmoid outputs."""

    def __init__(self, size: int, code: int, prng: Prng) -> None:
        # Small random weights between -1 and 1: equal weights would stay equal for ever.
        # encoder[j][i] connects input i to code neuron j; decoder[k][j] connects code neuron j to output k.
        self.encoder = []
        self.encoder_biases = []
        for _ in range(code):
            self.encoder.append([prng.next_double() * 2.0 - 1.0 for _ in range(size)])
            self.encoder_biases.append(prng.next_double() * 2.0 - 1.0)
        self.decoder = []
        self.decoder_biases = []
        for _ in range(size):
            self.decoder.append([prng.next_double() * 2.0 - 1.0 for _ in range(code)])
            self.decoder_biases.append(prng.next_double() * 2.0 - 1.0)

    def encode(self, pattern: list[float]) -> list[float]:
        """The code: each middle neuron outputs the sigmoid of its weighted sum."""
        code = []
        for j in range(len(self.encoder)):
            total = self.encoder_biases[j]
            for i in range(len(pattern)):
                total += self.encoder[j][i] * pattern[i]
            code.append(fmath.sigmoid(total))
        return code

    def decode(self, code: list[float]) -> list[float]:
        """The reconstruction: each output neuron's guess, between 0 and 1, that its bit is on."""
        output = []
        for k in range(len(self.decoder)):
            total = self.decoder_biases[k]
            for j in range(len(code)):
                total += self.decoder[k][j] * code[j]
            output.append(fmath.sigmoid(total))
        return output

    def train(self, pattern: list[float], rate: float, view: TracedNet) -> None:
        """One step of gradient descent on one pattern: the pattern is both the input and the target."""
        view.clear()
        view.activate(0, pattern)
        code = self.encode(pattern)
        view.activate(1, code)
        output = self.decode(code)
        view.activate(2, output)

        # With sigmoid outputs and cross-entropy loss, each output's error is just output minus target.
        output_errors = [output[k] - pattern[k] for k in range(len(pattern))]
        view.error(2, output_errors)
        # Each code neuron is blamed by every output it feeds, scaled by the slope of its sigmoid.
        code_errors = []
        for j in range(len(code)):
            blame = 0.0
            for k in range(len(output)):
                blame += output_errors[k] * self.decoder[k][j]
            code_errors.append(blame * code[j] * (1.0 - code[j]))
        view.error(1, code_errors)

        # Update: move every weight against its share of the error.
        for k in range(len(output)):
            for j in range(len(code)):
                self.decoder[k][j] -= rate * output_errors[k] * code[j]
            self.decoder_biases[k] -= rate * output_errors[k]
        for j in range(len(code)):
            for i in range(len(pattern)):
                self.encoder[j][i] -= rate * code_errors[j] * pattern[i]
            self.encoder_biases[j] -= rate * code_errors[j]
        view.set_weights(2, self.decoder, self.decoder_biases)
        view.set_weights(1, self.encoder, self.encoder_biases)


def loss(network: Autoencoder, patterns: list[list[float]]) -> float:
    """Mean cross-entropy per bit between each pattern and its reconstruction."""
    total = 0.0
    for pattern in patterns:
        output = network.decode(network.encode(pattern))
        for k in range(len(pattern)):
            guess = min(max(output[k], 1e-12), 1.0 - 1e-12)  # keep the logarithm finite when the network is certain
            if pattern[k] == 1.0:
                total -= fmath.log(guess)
            else:
                total -= fmath.log(1.0 - guess)
    return total / (len(patterns) * len(patterns[0]))


def show_codes(network: Autoencoder, patterns: list[list[float]], codes: TracedPlane, points: list[int]) -> None:
    """Move each pattern's point to its code: where the two middle neurons put it."""
    for p in range(len(patterns)):
        code = network.encode(patterns[p])
        codes.move(points[p], code[0], code[1])


def run(input: dict, t: Tracer) -> None:
    t.legend("done", "Reconstructed")
    t.legend("rejected", "Not reconstructed")
    patterns = [[float(bit) for bit in pattern] for pattern in input["patterns"]]
    size = len(patterns[0])
    network = Autoencoder(size, 2, Prng(input["seed"]))
    bits = ["bit " + str(i + 1) for i in range(size)]
    view = t.net("network", [size, 2, size], bits, bits)
    view.set_weights(1, network.encoder, network.encoder_biases)
    view.set_weights(2, network.decoder, network.decoder_biases)

    # The code space: one point per pattern, at the outputs of the two middle neurons.
    codes = t.plane("codes", {"x_min": 0, "x_max": 1, "y_min": 0, "y_max": 1, "x_label": "code 1", "y_label": "code 2"})
    points = []
    for p in range(len(patterns)):
        code = network.encode(patterns[p])
        point = codes.add(code[0], code[1], "".join(str(int(bit)) for bit in patterns[p]))
        codes.group(point, p)
        points.append(point)
    chart = t.plot("loss", ["loss"], "epoch", "cross-entropy per bit")
    chart.add("loss", 0, loss(network, patterns))

    epochs = input["epochs"]
    every = input["every"]
    rate = input["rate"]
    for epoch in range(1, epochs + 1):
        for pattern in patterns:
            network.train(pattern, rate, view)
        if epoch == 1:
            t.note("Later epochs repeat exactly these steps. From here on only the codes, the weights and the loss are shown")
            view.clear()
            t.pause()  # training goes on, but its steps are no longer recorded
        if epoch % every == 0 or epoch == epochs:
            t.resume()
            t.set("epoch", epoch)
            view.set_weights(1, network.encoder, network.encoder_biases)
            view.set_weights(2, network.decoder, network.decoder_biases)
            show_codes(network, patterns, codes, points)
            chart.add("loss", epoch, loss(network, patterns))
            t.pause()
    t.resume()

    # Push each pattern through the trained network: is every bit of the copy on the right side of 1/2?
    reconstruction = t.table("reconstruction", ["".join(str(int(bit)) for bit in p) for p in patterns], bits)
    for p in range(len(patterns)):
        view.clear()
        view.activate(0, patterns[p])
        code = network.encode(patterns[p])
        view.activate(1, code)
        output = network.decode(code)
        view.activate(2, output)
        right = True
        for k in range(size):
            reconstruction.set_real(p, k, output[k])
            if (output[k] >= 0.5) != (patterns[p][k] == 1.0):
                right = False
        codes.mark(points[p], "done" if right else "rejected")
