"""Machine-learning topics checked against independent computations."""

import io
import json
import math

from hypothesis import given, settings
from hypothesis import strategies as st

from algoviz import Prng, Tracer
from topics.machine_learning import multilayer_perceptron as mlp

XOR = [[0, 0, 0], [0, 1, 1], [1, 0, 1], [1, 1, 0]]
UNIT_SQUARE = {"x_min": 0, "x_max": 1, "y_min": 0, "y_max": 1}

example = st.tuples(st.floats(0, 1), st.floats(0, 1), st.sampled_from([0, 1])).map(list)


def quiet_view(hidden: int):
    return Tracer.none().net("network", [2, hidden, 1])


def example_loss(network: mlp.Network, x: float, y: float, target: float) -> float:
    output = network.predict(x, y)
    return -math.log(output) if target == 1 else -math.log(1.0 - output)


@settings(max_examples=40, deadline=None)
@given(hidden=st.integers(1, 4), seed=st.integers(0, 10**6), point=example)
def test_backpropagation_matches_a_numerical_gradient(hidden, seed, point):
    """Nudge each weight by a tiny amount and measure the slope of the loss directly."""
    x, y, target = point
    rate = 1e-3
    network = mlp.Network(hidden, Prng(seed))
    before = [row[:] for row in network.hidden_weights], network.hidden_biases[:], network.output_weights[:], network.output_bias

    def slope(read, write):
        original = read()
        step = 1e-6
        write(original + step)
        up = example_loss(network, x, y, target)
        write(original - step)
        down = example_loss(network, x, y, target)
        write(original)
        return (up - down) / (2 * step)

    def setter(container, index):
        return lambda value: container.__setitem__(index, value)

    expected = []
    for j in range(hidden):
        for i in range(2):
            expected.append(slope(lambda j=j, i=i: network.hidden_weights[j][i], setter(network.hidden_weights[j], i)))
        expected.append(slope(lambda j=j: network.hidden_biases[j], setter(network.hidden_biases, j)))
        expected.append(slope(lambda j=j: network.output_weights[j], setter(network.output_weights, j)))
    expected.append(slope(lambda: network.output_bias, lambda value: setattr(network, "output_bias", value)))

    network.train(x, y, target, rate, quiet_view(hidden))
    actual = []
    for j in range(hidden):
        for i in range(2):
            actual.append((before[0][j][i] - network.hidden_weights[j][i]) / rate)
        actual.append((before[1][j] - network.hidden_biases[j]) / rate)
        actual.append((before[2][j] - network.output_weights[j]) / rate)
    actual.append((before[3] - network.output_bias) / rate)

    for a, e in zip(actual, expected):
        assert math.isclose(a, e, rel_tol=1e-3, abs_tol=1e-5)


@settings(max_examples=40, deadline=None)
@given(hidden=st.integers(1, 4), seed=st.integers(0, 10**6), point=example)
def test_a_small_step_does_not_raise_the_loss_on_that_example(hidden, seed, point):
    x, y, target = point
    network = mlp.Network(hidden, Prng(seed))
    before = example_loss(network, x, y, target)
    network.train(x, y, target, 0.01, quiet_view(hidden))
    assert example_loss(network, x, y, target) <= before + 1e-12


def test_four_hidden_neurons_learn_xor():
    network = mlp.Network(4, Prng(3))
    view = quiet_view(4)
    for _ in range(100):
        for x, y, target in XOR:
            network.train(x, y, target, 0.5, view)
    assert [network.predict(x, y) >= 0.5 for x, y, _ in XOR] == [False, True, True, False]
    assert mlp.loss(network, XOR) < 0.05


@given(seed=st.integers(0, 10**4))
@settings(max_examples=15, deadline=None)
def test_one_hidden_neuron_never_learns_xor(seed):
    """One hidden neuron means one line, and no line separates XOR."""
    network = mlp.Network(1, Prng(seed))
    view = quiet_view(1)
    for _ in range(150):
        for x, y, target in XOR:
            network.train(x, y, target, 0.5, view)
    right = sum((network.predict(x, y) >= 0.5) == (target == 1) for x, y, target in XOR)
    assert right <= 3


def test_the_trace_shows_the_first_epoch_in_full_and_then_only_reports():
    out = io.StringIO()
    t = Tracer(out)
    t.header("machine-learning/multilayer-perceptron", "test")
    mlp.run({"plane": UNIT_SQUARE, "examples": XOR, "hidden": 3, "epochs": 20, "rate": 0.5, "every": 5, "seed": 1}, t)
    events = [json.loads(line) for line in out.getvalue().splitlines()][1:]
    errors = [e for e in events if e["op"] == "net.error"]
    assert len(errors) == 2 * len(XOR)  # only the first epoch's backward passes are recorded
    reports = [e["x"] for e in events if e["op"] == "plot.add"]
    assert reports == [0, 5, 10, 15, 20]
    loss = [e["y"] for e in events if e["op"] == "plot.add"]
    assert loss[-1] < loss[0]
    assert sum(e["op"] == "plane.mark" for e in events) == len(XOR)
