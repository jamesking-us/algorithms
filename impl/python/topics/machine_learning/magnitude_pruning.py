"""Magnitude pruning and the lottery ticket: remove the smallest weights of a trained network, in rounds.

A small network is trained on points of the plane. Each round removes the weights smallest in size until a
given share of all the weights is gone, measures the network as it is, then retrains what is left. The lottery
ticket check then takes the surviving connections (the mask) back to the start: once with the values they had
before any training ("rewound"), once with fresh random values, and trains each from there.
"""

from algoviz import Prng, TracedNet, TracedPlane, TracedPlot, Tracer, fmath

PARTS = 3  # weights per hidden neuron: from x, from y, and to the output


def label(rule: str, x: float, y: float) -> int:
    """The task: which points of the square from -1 to 1 are class 1."""
    if rule == "band":
        return 1 if -0.4 < x < 0.4 else 0
    if rule == "circle":
        return 1 if x * x + y * y < 0.45 else 0
    return 1 if x > -0.2 and y > -0.2 else 0  # "corner"


def make_points(prng: Prng, count: int, rule: str) -> list[list[float]]:
    """`count` points drawn evenly over the square, each with its class: [x, y, class]."""
    points = []
    for _ in range(count):
        x = prng.next_double() * 2.0 - 1.0
        y = prng.next_double() * 2.0 - 1.0
        points.append([x, y, float(label(rule, x, y))])
    return points


class Network:
    """Two inputs, one hidden layer of tanh neurons, one sigmoid output.

    Weight k belongs to hidden neuron k // 3: part 0 comes from x, part 1 from y, part 2 goes to the output.
    Biases are never pruned.
    """

    def __init__(self, hidden_weights: list[list[float]], hidden_biases: list[float], output_weights: list[float],
                 output_bias: float) -> None:
        self.hidden_weights = [[w[0], w[1]] for w in hidden_weights]
        self.hidden_biases = list(hidden_biases)
        self.output_weights = list(output_weights)
        self.output_bias = output_bias

    def copy(self) -> "Network":
        return Network(self.hidden_weights, self.hidden_biases, self.output_weights, self.output_bias)

    def size(self) -> int:
        return PARTS * len(self.hidden_biases)

    def weight(self, k: int) -> float:
        j = k // PARTS
        return self.output_weights[j] if k % PARTS == 2 else self.hidden_weights[j][k % PARTS]

    def set_weight(self, k: int, value: float) -> None:
        j = k // PARTS
        if k % PARTS == 2:
            self.output_weights[j] = value
        else:
            self.hidden_weights[j][k % PARTS] = value

    def hidden_outputs(self, x: float, y: float) -> list[float]:
        outputs = []
        for j in range(len(self.hidden_biases)):
            weights = self.hidden_weights[j]
            outputs.append(fmath.tanh(self.hidden_biases[j] + weights[0] * x + weights[1] * y))
        return outputs

    def predict(self, x: float, y: float) -> float:
        """The probability the network gives to class 1."""
        hidden = self.hidden_outputs(x, y)
        total = self.output_bias
        for j in range(len(hidden)):
            total += self.output_weights[j] * hidden[j]
        return fmath.sigmoid(total)


def random_network(hidden: int, prng: Prng) -> Network:
    """Weights drawn evenly from -1 to 1, biases at zero."""
    hidden_weights = []
    for _ in range(hidden):
        from_x = prng.next_double() * 2.0 - 1.0
        from_y = prng.next_double() * 2.0 - 1.0
        hidden_weights.append([from_x, from_y])
    output_weights = [prng.next_double() * 2.0 - 1.0 for _ in range(hidden)]
    return Network(hidden_weights, [0.0] * hidden, output_weights, 0.0)


def train(network: Network, alive: list[bool], points: list[list[float]], epochs: int, rate: float) -> None:
    """Full-batch gradient descent on the mean cross-entropy. A removed weight stays at zero: it is never updated."""
    hidden = len(network.hidden_biases)
    for _ in range(epochs):
        slopes = [0.0] * network.size()
        bias_slopes = [0.0] * hidden
        output_bias_slope = 0.0
        for x, y, target in points:
            values = network.hidden_outputs(x, y)
            total = network.output_bias
            for j in range(hidden):
                total += network.output_weights[j] * values[j]
            error = fmath.sigmoid(total) - target
            output_bias_slope += error
            for j in range(hidden):
                slopes[PARTS * j + 2] += error * values[j]
                back = error * network.output_weights[j] * (1.0 - values[j] * values[j])
                slopes[PARTS * j] += back * x
                slopes[PARTS * j + 1] += back * y
                bias_slopes[j] += back
        count = len(points)
        for k in range(network.size()):
            if alive[k]:
                network.set_weight(k, network.weight(k) - rate * slopes[k] / count)
        for j in range(hidden):
            network.hidden_biases[j] -= rate * bias_slopes[j] / count
        network.output_bias -= rate * output_bias_slope / count


def accuracy(network: Network, points: list[list[float]]) -> int:
    """The percentage of points the network puts in the right class."""
    right = 0
    for x, y, target in points:
        if (network.predict(x, y) >= 0.5) == (target == 1.0):
            right += 1
    return 100 * right // len(points)


def prune(network: Network, alive: list[bool], keep: int) -> int:
    """Remove the smallest surviving weights (by size; the lower number first on a tie) until `keep` are left."""
    survivors = [k for k in range(network.size()) if alive[k]]
    survivors.sort(key=lambda k: (abs(network.weight(k)), k))
    removed = 0
    for k in survivors[: len(survivors) - keep]:
        alive[k] = False
        network.set_weight(k, 0.0)
        removed += 1
    return removed


def masked(network: Network, alive: list[bool]) -> Network:
    """A copy of the network with the removed weights set to zero."""
    copy = network.copy()
    for k in range(copy.size()):
        if not alive[k]:
            copy.set_weight(k, 0.0)
    return copy


def show(network: Network, view: TracedNet, plane: TracedPlane) -> None:
    """Draw the weights (a removed one is a faint zero) and the network's output over the plane."""
    view.set_weights(1, network.hidden_weights, network.hidden_biases)
    view.set_weights(2, [network.output_weights], [network.output_bias])
    plane.set_field(21, 21, network.predict, False, 0.0, 1.0)


def run(input: dict, t: Tracer) -> None:
    prng = Prng(input["seed"])
    rule = input["rule"]
    training = make_points(prng, input["train"], rule)
    test = make_points(prng, input["test"], rule)
    hidden = input["hidden"]
    epochs = input["epochs"]
    rate = input["rate"]
    network = random_network(hidden, prng)
    start = network.copy()  # the values every weight had before training, kept for rewinding
    alive = [True] * network.size()
    total = network.size()

    t.legend("done", "Rewound beats a fresh start")
    t.legend("rejected", "No better than the commoner class")
    view = t.net("network", [2, hidden, 1], ["x", "y"], ["class 1"])
    plane = t.plane("output", input["plane"])
    for x, y, target in training:
        plane.group(plane.add(x, y), int(target))
    rounds = input["rounds"]
    rows = ["dense"] + [f"{share}% removed" for share in rounds]
    table = t.table("rounds", rows, ["weights", "pruned", "retrained", "rewound", "fresh start"])
    chart = t.plot("test accuracy", ["pruned", "retrained", "rewound", "fresh start"], "% of weights removed",
                   "test accuracy %", y_range=(0, 100))
    ones = 0
    for point in test:
        if point[2] == 1.0:
            ones += 1
    majority = 100 * max(ones, len(test) - ones) // len(test)
    chart.reference("always the commoner class", majority)

    train(network, alive, training, epochs, rate)
    dense = accuracy(network, test)
    show(network, view, plane)
    table.set(0, 0, total)
    table.set(0, 1, dense)
    chart.reference("dense", dense)
    t.note(f"The dense network after {epochs} epochs: {total} weights, {dense}% right on {len(test)} test points")

    best_gap = 0
    best_round = 0
    keep = total
    for r in range(len(rounds)):
        row = r + 1
        share = rounds[r]
        keep = total - (total * share + 50) // 100
        removed = prune(network, alive, keep)
        t.set("weights left", keep)
        show(network, view, plane)
        pruned = accuracy(network, test)
        table.set(row, 0, keep)
        table.set(row, 1, pruned)
        chart.add("pruned", share, pruned)
        t.note(f"Remove the {removed} smallest weights: {keep} of {total} are left, and without retraining {pruned}% are right")

        train(network, alive, training, input["retrain"], rate)
        show(network, view, plane)
        retrained = accuracy(network, test)
        table.set(row, 2, retrained)
        chart.add("retrained", share, retrained)

        # The lottery ticket check: the same mask, trained from the start.
        ticket = masked(start, alive)
        view.set_weights(1, ticket.hidden_weights, ticket.hidden_biases)
        view.set_weights(2, [ticket.output_weights], [ticket.output_bias])
        train(ticket, alive, training, epochs, rate)
        show(ticket, view, plane)
        rewound = accuracy(ticket, test)
        table.set(row, 3, rewound)
        chart.add("rewound", share, rewound)

        fresh = masked(random_network(hidden, prng), alive)
        view.set_weights(1, fresh.hidden_weights, fresh.hidden_biases)
        view.set_weights(2, [fresh.output_weights], [fresh.output_bias])
        train(fresh, alive, training, epochs, rate)
        show(fresh, view, plane)
        restarted = accuracy(fresh, test)
        table.set(row, 4, restarted)
        chart.add("fresh start", share, restarted)
        if rewound - restarted > best_gap:
            best_gap = rewound - restarted
            best_round = row
        t.note(f"Retrained, the pruned network gets {retrained}%. The same {keep} connections trained from the start: {rewound}% with their original starting values, {restarted}% with fresh ones")
        show(network, view, plane)

    if best_gap >= 5:
        table.mark(best_round, 3, "done")
        t.note(f"At {rows[best_round]} the rewound ticket beats a fresh start by {best_gap} points: here the starting values matter, not only which connections survive")
    else:
        t.note("Fresh starting values do as well as the rewound ones here: on this task the mask alone carries what was learnt")
    last = len(rounds)
    if table.value(last, 2) <= majority + 2:
        table.mark(last, 2, "rejected")
        t.note(f"With {keep} weights left even retraining does no better than always answering the commoner class ({majority}%): too much was removed")
