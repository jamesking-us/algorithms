"""Recurrent network: one small layer of tanh neurons fed its own previous state, unrolled over a sequence and trained by backpropagation through time."""

from algoviz import Prng, TracedGrid, TracedNet, Tracer, fmath


class Network:
    """An Elman network: input x, a hidden state h of tanh neurons, and a linear output y.

    h(t) = tanh(Wx·x(t) + Wh·h(t-1) + bh) and y(t) = v·h(t) + c, with h(0) = 0.
    The same weights are used at every step: the hidden state is what carries the past.
    """

    def __init__(self, hidden: int, prng: Prng) -> None:
        # Small random weights between -1 and 1: equal weights would stay equal for ever.
        # recurrent_weights[j][i] connects neuron i at the step before to neuron j now.
        self.input_weights = []
        self.recurrent_weights = []
        self.hidden_biases = []
        for _ in range(hidden):
            self.input_weights.append(prng.next_double() * 2.0 - 1.0)
            self.recurrent_weights.append([prng.next_double() * 2.0 - 1.0 for _ in range(hidden)])
            self.hidden_biases.append(prng.next_double() * 2.0 - 1.0)
        self.output_weights = [prng.next_double() * 2.0 - 1.0 for _ in range(hidden)]
        self.output_bias = prng.next_double() * 2.0 - 1.0

    def step(self, x: float, before: list[float]) -> list[float]:
        """The new hidden state from the input and the state one step before."""
        state = []
        for j in range(len(self.hidden_biases)):
            total = self.hidden_biases[j] + self.input_weights[j] * x
            for i in range(len(before)):
                total += self.recurrent_weights[j][i] * before[i]
            state.append(fmath.tanh(total))
        return state

    def output(self, state: list[float]) -> float:
        total = self.output_bias
        for j in range(len(state)):
            total += self.output_weights[j] * state[j]
        return total

    def cell_weights(self) -> list[list[float]]:
        """The weights into the hidden layer as the picture draws them: from x first, then from each earlier state."""
        return [[self.input_weights[j]] + self.recurrent_weights[j] for j in range(len(self.hidden_biases))]


def loss(network: Network, xs: list[float], targets: list[float]) -> float:
    """Half the mean squared difference between output and target over the sequence."""
    state = [0.0] * len(network.hidden_biases)
    total = 0.0
    for t in range(len(xs)):
        state = network.step(xs[t], state)
        difference = network.output(state) - targets[t]
        total += 0.5 * difference * difference
    return total / len(xs)


class Trainer:
    """Runs the network over the sequence and back again, showing each step on the picture and the tables."""

    def __init__(self, network: Network, view: TracedNet, sequence: TracedGrid, states: TracedGrid) -> None:
        self.network = network
        self.view = view
        self.sequence = sequence  # rows: input, target, output, error; one column per step
        self.states = states  # one row per hidden neuron; column 0 is the starting state

    def forward(self) -> tuple[list[list[float]], list[float]]:
        """Unroll the network over the sequence. Returns the hidden states, h(0) first, and the outputs."""
        hidden = len(self.network.hidden_biases)
        history = [[0.0] * hidden]
        outputs = []
        for t in range(self.sequence.cols()):
            x = self.sequence.get_real(0, t)
            self.view.activate(0, [x] + history[t])
            state = self.network.step(x, history[t])
            self.view.activate(1, state)
            for j in range(hidden):
                self.states.set_real(j, t + 1, state[j])
            y = self.network.output(state)
            self.view.activate(2, [y])
            self.sequence.set_real(2, t, y)
            history.append(state)
            outputs.append(y)
        return history, outputs

    def backward(self, history: list[list[float]], outputs: list[float], targets: list[float], rate: float, chunk: int) -> None:
        """Backpropagation through time: walk the steps in reverse, passing blame from each state to the one before.

        The blame stops at the start of every chunk of `chunk` steps (truncated backpropagation),
        so no weight is ever changed to help an output more than `chunk` - 1 steps later.
        """
        network = self.network
        hidden = len(network.hidden_biases)
        steps = self.sequence.cols()
        input_slope = [0.0] * hidden
        recurrent_slope = [[0.0] * hidden for _ in range(hidden)]
        bias_slope = [0.0] * hidden
        output_slope = [0.0] * hidden
        output_bias_slope = 0.0
        carried = [0.0] * hidden  # the blame passed back to h(t) from step t + 1
        for t in range(steps - 1, -1, -1):
            error = outputs[t] - targets[t]
            self.sequence.set_real(3, t, error)
            self.view.error(2, [error])
            state = history[t + 1]
            before = history[t]
            # Blame on each neuron's weighted sum: from the output now, plus from the future, times the slope of tanh.
            blame = []
            for j in range(hidden):
                blame.append((network.output_weights[j] * error + carried[j]) * (1.0 - state[j] * state[j]))
            self.view.error(1, blame)
            for j in range(hidden):
                output_slope[j] += error * state[j]
                input_slope[j] += blame[j] * self.sequence.real_value(0, t)
                for i in range(hidden):
                    recurrent_slope[j][i] += blame[j] * before[i]
                bias_slope[j] += blame[j]
            output_bias_slope += error
            # Pass the blame back to the state one step earlier, unless this step starts a chunk.
            if t % chunk == 0:
                carried = [0.0] * hidden
            else:
                carried = []
                for i in range(hidden):
                    total = 0.0
                    for j in range(hidden):
                        total += network.recurrent_weights[j][i] * blame[j]
                    carried.append(total)
            x_blame = 0.0
            for j in range(hidden):
                x_blame += network.input_weights[j] * blame[j]
            self.view.error(0, [x_blame] + carried)

        # Update: every weight moves against the average of its slopes over the sequence.
        scale = rate / steps
        for j in range(hidden):
            network.output_weights[j] -= scale * output_slope[j]
            network.input_weights[j] -= scale * input_slope[j]
            for i in range(hidden):
                network.recurrent_weights[j][i] -= scale * recurrent_slope[j][i]
            network.hidden_biases[j] -= scale * bias_slope[j]
        network.output_bias -= scale * output_bias_slope
        self.view.set_weights(1, network.cell_weights(), network.hidden_biases)
        self.view.set_weights(2, [network.output_weights], [network.output_bias])


def run(input: dict, t: Tracer) -> None:
    # The sequence is a table: the inputs in row 0, the targets in row 1, and rows for the outputs and errors.
    sequence = t.grid("sequence", input["sequence"])
    xs = [sequence.real_value(0, k) for k in range(sequence.cols())]
    targets = [sequence.real_value(1, k) for k in range(sequence.cols())]
    hidden = input["hidden"]
    chunk = input["chunk"]
    network = Network(hidden, Prng(input["seed"]))

    states = t.table("hidden state", ["h" + str(j + 1) for j in range(hidden)], [str(k) for k in range(len(xs) + 1)])
    for j in range(hidden):
        states.set_real(j, 0, 0.0)
    view = t.net("network", [1 + hidden, hidden, 1], ["x"] + ["h" + str(j + 1) + " before" for j in range(hidden)], ["y"])
    view.set_weights(1, network.cell_weights(), network.hidden_biases)
    view.set_weights(2, [network.output_weights], [network.output_bias])
    chart = t.plot("loss", ["loss"], "epoch", "loss")
    t.set("chunk", chunk)
    trainer = Trainer(network, view, sequence, states)

    epochs = input["epochs"]
    every = input["every"]
    rate = input["rate"]
    chart.add("loss", 0, loss(network, xs, targets))
    for epoch in range(1, epochs + 1):
        t.set("epoch", epoch)
        history, outputs = trainer.forward()
        trainer.backward(history, outputs, targets, rate, chunk)
        if epoch == 1:
            t.note("Later epochs repeat exactly these steps. From here on only the loss and the weights are shown")
            view.clear()
            t.pause()  # training goes on, but its steps are no longer recorded
        if epoch % every == 0 or epoch == epochs:
            t.resume()
            t.set("epoch", epoch)
            view.set_weights(1, network.cell_weights(), network.hidden_biases)
            view.set_weights(2, [network.output_weights], [network.output_bias])
            chart.add("loss", epoch, loss(network, xs, targets))
            t.pause()
    t.resume()

    # Run the trained network over the sequence once more and compare its outputs with the targets.
    view.clear()
    _, outputs = trainer.forward()
    for k in range(len(xs)):
        error = outputs[k] - targets[k]
        sequence.set_real(3, k, error)
        sequence.mark(2, k, "done" if abs(error) < 0.25 else "rejected")
