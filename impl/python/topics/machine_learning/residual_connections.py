"""Residual connections and normalisation: what lets a deep, narrow network train at all.

One network, three wirings, the same starting weights. Plain: each layer replaces the signal,
h = ReLU(W·h + b). Residual: each layer adds to it, h = h + ReLU(W·h + b). Residual with normalisation:
the layer reads the signal rescaled to size 1, h = h + ReLU(W·(h / rms(h)) + b). Gradient descent with
momentum fits a curve; the bars show how much of the error signal reaches each layer on the way back.
"""

from algoviz import Prng, TracedArray, TracedPlane, Tracer, fmath

LIMIT = 10000.0  # a loss above this (or not a number) means training has blown up
FITTED = 0.02  # a loss below this counts as having fitted the curve
STARVED = 5  # a first layer whose bar is this low (percent of the largest) gets next to no error signal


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


class DeepNetwork:
    """One number in, `depth` layers of `width` units, one number out."""

    def __init__(self, depth: int, width: int, wiring: str, prng: Prng, scale: float) -> None:
        self.depth = depth
        self.width = width
        self.wiring = wiring
        self.w_in = [prng.next_gaussian() for _ in range(width)]
        self.b_in = [0.0] * width
        self.weights = [[[prng.next_gaussian() * scale for _ in range(width)] for _ in range(width)] for _ in range(depth)]
        self.biases = [[0.0] * width for _ in range(depth)]
        self.w_out = [prng.next_gaussian() * 0.5 for _ in range(width)]
        self.b_out = 0.0
        # One velocity per parameter, for momentum.
        self.v_w_in = [0.0] * width
        self.v_b_in = [0.0] * width
        self.v_weights = [[[0.0] * width for _ in range(width)] for _ in range(depth)]
        self.v_biases = [[0.0] * width for _ in range(depth)]
        self.v_w_out = [0.0] * width
        self.v_b_out = 0.0

    def forward(self, x: float) -> "Pass":
        """Run one input through the network, keeping what the backward pass will need."""
        run = Pass()
        h = [self.w_in[i] * x + self.b_in[i] for i in range(self.width)]
        run.streams.append(h)
        for layer in range(self.depth):
            size = 1.0
            read = h
            if self.wiring == "residual+norm":
                total = 0.0
                for i in range(self.width):
                    total += h[i] * h[i]
                size = square_root(total / self.width + 1e-6)
                read = [h[i] / size for i in range(self.width)]
            branch = []
            for j in range(self.width):
                total = self.biases[layer][j]
                for i in range(self.width):
                    total += self.weights[layer][j][i] * read[i]
                branch.append(total if total > 0.0 else 0.0)
            run.sizes.append(size)
            run.reads.append(read)
            run.branches.append(branch)
            h = branch if self.wiring == "plain" else [h[i] + branch[i] for i in range(self.width)]
            run.streams.append(h)
        total = self.b_out
        for i in range(self.width):
            total += self.w_out[i] * h[i]
        run.output = total
        return run

    def predict(self, x: float) -> float:
        return self.forward(x).output


class Pass:
    """What one forward pass leaves behind: the signal after each layer, and each layer's input and output."""

    def __init__(self) -> None:
        self.streams = []  # streams[k] is the signal entering layer k; the last one feeds the output
        self.sizes = []  # the size each layer divided its input by (1 unless normalising)
        self.reads = []  # what each layer read
        self.branches = []  # what each layer computed
        self.output = 0.0


class Slopes:
    """The slope of the loss for every parameter, summed over the examples, and the error signal per layer."""

    def __init__(self, depth: int, width: int) -> None:
        self.w_in = [0.0] * width
        self.b_in = [0.0] * width
        self.weights = [[[0.0] * width for _ in range(width)] for _ in range(depth)]
        self.biases = [[0.0] * width for _ in range(depth)]
        self.w_out = [0.0] * width
        self.b_out = 0.0
        self.signal = [0.0] * depth  # the mean size of the error arriving at each layer's units
        self.loss = 0.0


def backward(net: DeepNetwork, xs: list[float], ys: list[float]) -> Slopes:
    """Backpropagation over all the examples: the mean squared error and its slope for every parameter."""
    slopes = Slopes(net.depth, net.width)
    count = len(xs)
    width = net.width
    for k in range(count):
        run = net.forward(xs[k])
        error = run.output - ys[k]
        slopes.loss += error * error / count
        d_out = 2.0 * error / count
        slopes.b_out += d_out
        last = run.streams[net.depth]
        d_stream = []  # the slope of the loss for the signal leaving the current layer
        for i in range(width):
            slopes.w_out[i] += d_out * last[i]
            d_stream.append(d_out * net.w_out[i])
        for layer in range(net.depth - 1, -1, -1):
            # Through the ReLU: a unit that is switched off passes nothing back.
            d_branch = [d_stream[j] if run.branches[layer][j] > 0.0 else 0.0 for j in range(width)]
            d_read = [0.0] * width
            for j in range(width):
                slopes.signal[layer] += abs(d_branch[j]) / width
                slopes.biases[layer][j] += d_branch[j]
                for i in range(width):
                    slopes.weights[layer][j][i] += d_branch[j] * run.reads[layer][i]
                    d_read[i] += d_branch[j] * net.weights[layer][j][i]
            if net.wiring == "residual+norm":
                # Through h / rms(h): the part of the slope along h itself is removed.
                h = run.streams[layer]
                size = run.sizes[layer]
                along = 0.0
                for i in range(width):
                    along += d_read[i] * h[i]
                d_read = [d_read[i] / size - h[i] * along / (width * size * size * size) for i in range(width)]
            if net.wiring == "plain":
                d_stream = d_read
            else:
                # The skip connection: the slope passes straight through, and the layer's own share is added.
                d_stream = [d_stream[i] + d_read[i] for i in range(width)]
        for i in range(width):
            slopes.w_in[i] += d_stream[i] * xs[k]
            slopes.b_in[i] += d_stream[i]
    return slopes


def update(net: DeepNetwork, slopes: Slopes, rate: float, momentum: float) -> None:
    """One step of gradient descent with momentum on every parameter."""
    width = net.width
    for i in range(width):
        net.v_w_in[i] = momentum * net.v_w_in[i] - rate * slopes.w_in[i]
        net.w_in[i] += net.v_w_in[i]
        net.v_b_in[i] = momentum * net.v_b_in[i] - rate * slopes.b_in[i]
        net.b_in[i] += net.v_b_in[i]
        net.v_w_out[i] = momentum * net.v_w_out[i] - rate * slopes.w_out[i]
        net.w_out[i] += net.v_w_out[i]
    net.v_b_out = momentum * net.v_b_out - rate * slopes.b_out
    net.b_out += net.v_b_out
    for layer in range(net.depth):
        for j in range(width):
            net.v_biases[layer][j] = momentum * net.v_biases[layer][j] - rate * slopes.biases[layer][j]
            net.biases[layer][j] += net.v_biases[layer][j]
            for i in range(width):
                net.v_weights[layer][j][i] = momentum * net.v_weights[layer][j][i] - rate * slopes.weights[layer][j][i]
                net.weights[layer][j][i] += net.v_weights[layer][j][i]


def forward_growth(net: DeepNetwork, xs: list[float]) -> int:
    """The mean size of the signal leaving the last layer, as a percentage of its size entering the first."""
    first = 0.0
    last = 0.0
    for x in xs:
        run = net.forward(x)
        for i in range(net.width):
            first += abs(run.streams[0][i])
            last += abs(run.streams[net.depth][i])
    if first == 0.0:
        return 0
    return int(last / first * 100.0 + 0.5)


def show_signal(signal: list[float], bars: TracedArray) -> None:
    """Each layer's error signal as a percentage of the largest; only the bars that change are rewritten."""
    largest = 0.0
    for value in signal:
        if value > largest:
            largest = value
    for layer in range(len(signal)):
        share = int(signal[layer] / largest * 100.0 + 0.5) if largest > 0.0 else 0
        if bars.peek(layer) != share:
            bars.set(layer, share)


def clamp(value: float, low: float, high: float) -> float:
    return low if value < low else high if value > high else value


def run(input: dict, t: Tracer) -> None:
    depth = input["depth"]
    wiring = input["wiring"]
    count = input["points"]
    prng = Prng(input["seed"])
    net = DeepNetwork(depth, input["width"], wiring, prng, input["start"])
    xs = [-1.0 + 2.0 * k / (count - 1) for k in range(count)]
    ys = [fmath.sin(fmath.PI * x) for x in xs]

    t.legend("target", "The network's curve")
    plane = t.plane("fit", input["plane"])
    low = plane.y_min()
    high = plane.y_max()
    for k in range(count):
        plane.add(xs[k], ys[k])
    bars = t.array("error signal per layer", [0] * depth)
    bars.pointer("nearest the input", 0)
    bars.pointer("nearest the output", depth - 1)
    epochs = input["epochs"]
    chart = t.plot("loss", ["loss", "fitted below this"], "epoch", "mean squared error")
    chart.add("fitted below this", 0, FITTED)
    chart.add("fitted below this", epochs, FITTED)
    t.set("wiring", wiring)
    t.set("rate", input["rate"])
    growth = forward_growth(net, xs)
    t.set("signal after the last layer, % of the first", growth)
    if growth <= 2 and wiring == "plain":
        t.note("The signal has all but faded out by the last layer; the error signal fades the same way on its way back")
    elif growth >= 300 and wiring == "residual":
        t.note("Every layer adds to the signal it reads, so the signal grows from layer to layer, and so does the error coming back")
    elif wiring == "residual+norm":
        t.note("Every layer reads the signal rescaled to size 1, so what it adds does not grow with the signal")

    every = input["every"]
    first_loss = 0.0
    last_loss = 0.0
    silent = 0  # layers that no error signal entered at all in the last pass
    for epoch in range(epochs + 1):
        slopes = backward(net, xs, ys)
        if not slopes.loss <= LIMIT:
            t.set("epoch", epoch)
            t.note(f"The loss has passed {int(LIMIT)} at epoch {epoch}: the steps are throwing the weights further out each time")
            return
        if epoch == 0:
            first_loss = slopes.loss
        last_loss = slopes.loss
        silent = 0
        for value in slopes.signal:
            if value == 0.0:
                silent += 1
        if epoch % every == 0 or epoch == epochs:
            t.set("epoch", epoch)
            t.set("loss x 1000", int(slopes.loss * 1000.0 + 0.5))
            chart.add("loss", epoch, slopes.loss)
            show_signal(slopes.signal, bars)
            plane.path("curve", [(x, clamp(net.predict(x), low, high)) for x in xs], False, "target")
        if epoch < epochs:
            update(net, slopes, input["rate"], input["momentum"])

    if last_loss > 0.5 * first_loss and bars.peek(0) <= STARVED:
        t.note("The loss has hardly moved: almost no error signal reaches the early layers, so they never learn")
    elif last_loss > 0.5 * first_loss:
        t.note("The loss has hardly moved in these epochs")
    elif last_loss < FITTED and silent > 0 and wiring != "plain":
        t.note(f"The curve is fitted. Layers with every unit switched off (the empty bars): {silent} of {depth}. The skip connection carries the signal past them")
    elif last_loss < FITTED:
        t.note("The curve is fitted")
    else:
        t.note("The loss has fallen, but the curve is not fitted yet")
