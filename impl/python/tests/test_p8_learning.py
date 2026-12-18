"""Reverse-mode automatic differentiation, denoising diffusion, contrastive learning, message passing on a graph,
calibration, superposition and activation patching, each checked against an independent computation."""

import io
import json
import math
from pathlib import Path

import numpy as np
from hypothesis import assume, given, settings
from hypothesis import strategies as st

from algoviz import Prng, Tracer
from fuzzing import GENERATORS
from topics.machine_learning import activation_patching as ap
from topics.machine_learning import calibration as cal
from topics.machine_learning import contrastive_learning as cl
from topics.machine_learning import diffusion_model as dm
from topics.machine_learning import graph_neural_network as gnn
from topics.machine_learning import reverse_mode_autodiff as ad
from topics.machine_learning import superposition as sp

CATALOG = Path(__file__).resolve().parents[3] / "catalog"
MODULES = {
    "machine-learning/reverse-mode-autodiff": ad,
    "machine-learning/diffusion-model": dm,
    "machine-learning/contrastive-learning": cl,
    "machine-learning/graph-neural-network": gnn,
    "machine-learning/calibration": cal,
    "machine-learning/superposition": sp,
    "machine-learning/activation-patching": ap,
}

seeds = st.integers(0, 2**32)


def preset(topic: str, name: str) -> dict:
    return json.loads((CATALOG / topic / "inputs" / f"{name}.json").read_text(encoding="utf-8"))


def presets(topic: str) -> list[str]:
    return [entry["id"] for entry in json.loads((CATALOG / topic / "topic.json").read_text(encoding="utf-8"))["inputs"]]


def run_events(module, input: dict) -> list[dict]:
    out = io.StringIO()
    module.run(input, Tracer(out))
    return [json.loads(line) for line in out.getvalue().splitlines()]


def generated(topic: str, seed: int) -> dict:
    return GENERATORS[topic](Prng(seed))


def variables(events: list[dict]) -> dict:
    """Every variable's last value."""
    return {e["name"]: e["value"] for e in events if e["op"] == "var"}


def notes(events: list[dict]) -> list[str]:
    return [e["text"] for e in events if e["op"] == "note"]


def node_values(events: list[dict], id: str) -> dict[int, float]:
    """The number beside each node of a graph at the end of the run."""
    return {e["node"]: e["value"] for e in events if e["op"] == "graph.value" and e["id"] == id}


def point_positions(events: list[dict], id: str) -> dict[int, tuple[float, float]]:
    """Where each point of a plane is at the end of the run."""
    return {e["point"]: (e["x"], e["y"]) for e in events if e["op"] in ("plane.add", "plane.move") and e["id"] == id}


def table_values(events: list[dict], id: str) -> dict[tuple[int, int], float]:
    """The numbers a table holds at the end of the run."""
    return {(e["r"], e["c"]): e["value"] for e in events if e["op"] == "grid.set" and e["id"] == id}


def series(events: list[dict], id: str, name: str) -> list[tuple[float, float]]:
    return [(e["x"], e["y"]) for e in events if e["op"] == "plot.add" and e["id"] == id and e["series"] == name]


def silent_graph(spec: dict):
    return Tracer(io.StringIO()).graph("g", spec)


def test_every_preset_is_short_enough_to_watch():
    for topic, module in MODULES.items():
        listed = presets(topic)
        assert 3 <= len(listed) <= 4, topic
        for name in listed:
            assert 30 <= len(run_events(module, preset(topic, name))) <= 500, (topic, name)


def test_generators_produce_runnable_inputs():
    for topic, module in MODULES.items():
        for seed in range(30):
            assert len(run_events(module, generated(topic, seed))) > 0


def test_no_library_square_root_or_power():
    for module in MODULES.values():
        source = Path(module.__file__).read_text(encoding="utf-8")
        assert "import math" not in source and "**" not in source and "pow(" not in source, module.__name__


# --- reverse-mode automatic differentiation ----------------------------------------------------------------


def operands_of(input: dict) -> list[list[int]]:
    lists = [[] for _ in input["ops"]]
    for u, v in input["graph"]["edges"]:
        lists[v].append(u)
    return lists


def evaluate_graph(input: dict, values: list[float], held: dict[int, float] | None = None) -> list[float]:
    """Every node's value, computed with the math library. `held` replaces the value of some nodes."""
    operands = operands_of(input)
    result = []
    given = iter(values)
    for node, op in enumerate(input["ops"]):
        args = [result[u] for u in operands[node]]
        if op == "input":
            value = next(given)
        elif op == "add":
            value = math.fsum(args)
        elif op == "mul":
            value = math.prod(args)
        elif op == "tanh":
            value = math.tanh(args[0])
        else:
            value = math.exp(args[0])
        result.append(held[node] if held and node in held else value)
    return result


def forward_mode(input: dict, seed_node: int) -> float:
    """d(output) / d(seed node) by carrying a (value, derivative) pair forward through the graph: the other
    way round from the topic, and exact."""
    operands = operands_of(input)
    pairs = []
    given = iter(input["inputs"])
    for node, op in enumerate(input["ops"]):
        args = [pairs[u] for u in operands[node]]
        if op == "input":
            pair = (float(next(given)), 0.0)
        elif op == "add":
            pair = (sum(a[0] for a in args), sum(a[1] for a in args))
        elif op == "mul":
            value = math.prod(a[0] for a in args)
            slope = sum(args[k][1] * math.prod(a[0] for j, a in enumerate(args) if j != k) for k in range(len(args)))
            pair = (value, slope)
        elif op == "tanh":
            pair = (math.tanh(args[0][0]), (1 - math.tanh(args[0][0]) ** 2) * args[0][1])
        else:
            pair = (math.exp(args[0][0]), math.exp(args[0][0]) * args[0][1])
        if node == seed_node:
            pair = (pair[0], 1.0)
        pairs.append(pair)
    return pairs[-1][1]


def close(a: float, b: float, tolerance: float) -> bool:
    return abs(a - b) <= tolerance * max(1.0, abs(a), abs(b))


@given(seeds)
@settings(max_examples=150, deadline=None)
def test_autodiff_matches_forward_mode_at_every_node(seed):
    input = generated("machine-learning/reverse-mode-autodiff", seed)
    events = run_events(ad, input)
    gradients = node_values(events, "gradients")
    values = node_values(events, "values")
    reference = evaluate_graph(input, input["inputs"])
    for node in range(len(input["ops"])):
        assert close(values[node], reference[node], 1e-9)
        assert close(gradients[node], forward_mode(input, node), 1e-9), (input, node)


@given(seeds)
@settings(max_examples=150, deadline=None)
def test_autodiff_matches_finite_differences(seed):
    input = generated("machine-learning/reverse-mode-autodiff", seed)
    reported = variables(run_events(ad, input))
    labels = [node["label"] for node in input["graph"]["nodes"]]
    step = 1e-5
    for k in range(len(input["inputs"])):
        up = list(input["inputs"])
        down = list(input["inputs"])
        up[k] += step
        down[k] -= step
        slope = (evaluate_graph(input, up)[-1] - evaluate_graph(input, down)[-1]) / (2 * step)
        assert close(reported[f"d{labels[-1]}/d{labels[k]}"], slope, 1e-4), (input, k)


def test_autodiff_presets_give_the_derivatives_worked_by_hand():
    topic = "machine-learning/reverse-mode-autodiff"
    simple = variables(run_events(ad, preset(topic, "sum-then-product")))
    assert (simple["output"], simple["df/dx"], simple["df/dy"], simple["df/dz"]) == (-12.0, -4.0, -4.0, 3.0)
    shared = variables(run_events(ad, preset(topic, "shared-variable")))
    # f = (x + y) * x * y at x = 2, y = 3: df/dx = 2xy + y^2 = 21 and df/dy = x^2 + 2xy = 16.
    assert (shared["output"], shared["df/dx"], shared["df/dy"]) == (30.0, 21.0, 16.0)
    neuron = variables(run_events(ad, preset(topic, "neuron")))
    slope = 1 - math.tanh(1 * 0.5 + -2 * -0.25 + 0.2) ** 2
    assert close(neuron["dh/dw1"], slope * 1, 1e-9) and close(neuron["dh/dw2"], slope * -2, 1e-9)
    assert close(neuron["dh/dx1"], slope * 0.5, 1e-9) and close(neuron["dh/db"], slope, 1e-9)
    curved = variables(run_events(ad, preset(topic, "exp-on-one-path")))
    assert close(curved["df/dx"], 2 * math.e + 1, 1e-9) and close(curved["df/dy"], 0.5 * math.e, 1e-9)


def test_a_variable_used_twice_receives_two_contributions():
    events = run_events(ad, preset("machine-learning/reverse-mode-autodiff", "shared-variable"))
    seen = [e["value"] for e in events if e["op"] == "graph.value" and e["id"] == "gradients" and e["node"] == 0]
    assert seen == [15.0, 21.0]  # first through q = x * y (5 * 3), then p = x + y adds its 6


@given(st.floats(-1e6, 1e6))
def test_brief_is_the_number_to_three_decimals(x):
    text = ad.brief(x)
    assert abs(float(text) - x) <= 0.0005 + 1e-9 * abs(x)
    assert text == "0" or float(text) != 0
    assert "." not in text or not text.endswith("0")
    assert "." not in text or len(text.split(".")[1]) <= 3


# --- denoising diffusion -----------------------------------------------------------------------------------

coordinates = st.floats(-3, 3)


@given(st.floats(0, 1e6))
def test_square_root_matches_the_library(x):
    assert close(dm.square_root(x), math.sqrt(x), 1e-12)
    assert close(cl.square_root(x), math.sqrt(x), 1e-12)


def log_density(x: float, y: float, data: np.ndarray, signal: float) -> float:
    """The log of the noised data's density, up to a constant: a mixture of equal Gaussians."""
    squares = ((np.array([x, y]) - math.sqrt(signal) * data) ** 2).sum(axis=1)
    exponents = -squares / (2 * (1 - signal))
    return float(exponents.max() + np.log(np.exp(exponents - exponents.max()).sum()))


@given(coordinates, coordinates, st.lists(st.tuples(coordinates, coordinates), min_size=1, max_size=6), st.floats(0.05, 0.9))
@settings(max_examples=200, deadline=None)
def test_score_is_the_slope_of_the_log_density(x, y, data, signal):
    points = np.array(data, dtype=float)
    sx, sy = dm.score(x, y, [list(p) for p in data], signal)
    step = 1e-5
    slope_x = (log_density(x + step, y, points, signal) - log_density(x - step, y, points, signal)) / (2 * step)
    slope_y = (log_density(x, y + step, points, signal) - log_density(x, y - step, points, signal)) / (2 * step)
    assert close(sx, slope_x, 1e-4) and close(sy, slope_y, 1e-4)


@given(st.integers(1, 30), st.floats(0.001, 0.5), st.floats(0.5, 0.95))
def test_schedule_is_a_straight_line_and_a_running_product(steps, first, last):
    schedule = dm.Schedule(steps, first, last)
    assert len(schedule.beta) == len(schedule.signal) == steps + 1
    assert schedule.beta[1] == first and (steps == 1 or close(schedule.beta[steps], last, 1e-12))
    assert np.allclose(np.diff(schedule.beta[1:]), (last - first) / max(1, steps - 1))
    assert np.allclose(schedule.signal, np.cumprod(1 - np.array(schedule.beta)))


@given(coordinates, coordinates, st.floats(0.01, 0.9), seeds)
def test_noise_step_keeps_part_of_the_point_and_adds_scaled_noise(x, y, beta, seed):
    reference = Prng(seed)
    noise_x = reference.next_gaussian()
    noise_y = reference.next_gaussian()
    new_x, new_y = dm.noise_step(x, y, beta, Prng(seed))
    assert close(new_x, math.sqrt(1 - beta) * x + math.sqrt(beta) * noise_x, 1e-12)
    assert close(new_y, math.sqrt(1 - beta) * y + math.sqrt(beta) * noise_y, 1e-12)


def test_noising_ends_as_noise_of_unit_variance():
    schedule = dm.Schedule(40, 0.002, 0.2)
    prng = Prng(7)
    xs = [1.6] * 4000
    for level in range(1, 41):
        xs = [dm.noise_step(x, 0.0, schedule.beta[level], prng)[0] for x in xs]
    assert schedule.signal[40] < 0.02
    assert abs(float(np.mean(xs))) < 0.3 and abs(float(np.var(xs)) - 1) < 0.1


@given(seeds)
@settings(max_examples=100, deadline=None)
def test_samples_end_inside_the_data(seed):
    """The last step lands on a weighted average of the data points, so nothing can end outside their box;
    with a single data point every sample lands exactly on it."""
    input = generated("machine-learning/diffusion-model", seed)
    events = run_events(dm, input)
    count = len(input["data"])
    positions = point_positions(events, "sampling")
    samples = [positions[k] for k in range(count, count + input["samples"])]
    xs = [d[0] for d in input["data"]]
    ys = [d[1] for d in input["data"]]
    for x, y in samples:
        assert min(xs) - 1e-9 <= x <= max(xs) + 1e-9 and min(ys) - 1e-9 <= y <= max(ys) + 1e-9
        if len(set(map(tuple, input["data"]))) == 1:
            assert close(x, xs[0], 1e-9) and close(y, ys[0], 1e-9)
    nearest = [min((x - a) ** 2 + (y - b) ** 2 for a, b in input["data"]) for x, y in samples]
    assert close(variables(events)["distance to the data"], float(np.mean(nearest)), 1e-9)


def test_diffusion_presets_show_what_they_claim():
    topic = "machine-learning/diffusion-model"
    fine = run_events(dm, preset(topic, "ring"))
    coarse = run_events(dm, preset(topic, "ring-coarse-steps"))
    other = run_events(dm, preset(topic, "ring-another-seed"))
    clusters = run_events(dm, preset(topic, "two-clusters"))
    assert variables(fine)["distance to the data"] < 1e-3 and variables(other)["distance to the data"] < 1e-3
    assert variables(coarse)["distance to the data"] > 0.05
    assert "too coarse" in notes(coarse)[-1] and "landed on the shape" in notes(fine)[-1]
    # A different seed gives different samples of the same shape.
    count = len(preset(topic, "ring")["data"])
    assert point_positions(fine, "sampling")[count] != point_positions(other, "sampling")[count]
    # Forward, the distance to the (shrunken) data grows; backward it comes down again.
    forward = [y for _, y in series(fine, "distance", "noising")]
    backward = [y for _, y in series(fine, "distance", "sampling")]
    assert forward[-1] > 0.5 and backward[0] > 0.5 and backward[-1] < 1e-3
    # Both clusters are visited, the big one more often.
    spec = preset(topic, "two-clusters")
    positions = point_positions(clusters, "sampling")
    left = sum(1 for k in range(len(spec["data"]), len(spec["data"]) + spec["samples"]) if positions[k][0] < 0)
    assert 0 < spec["samples"] - left < left


# --- contrastive learning ----------------------------------------------------------------------------------

angles = st.lists(st.floats(0, 6.28), min_size=2, max_size=8).filter(lambda a: len(a) % 2 == 0)
temperatures = st.sampled_from([0.1, 0.2, 0.5, 1.0, 2.0])


def on_circle(angles_: list[float]) -> list[list[float]]:
    return [[math.cos(a), math.sin(a)] for a in angles_]


def reference_loss(u: np.ndarray, temperature: float, push: bool) -> float:
    """InfoNCE with numpy: for each view, cross-entropy of a softmax over the other views, the partner being right."""
    n = len(u)
    scores = u @ u.T / temperature
    total = 0.0
    for i in range(n):
        partner = i ^ 1
        if push:
            others = [k for k in range(n) if k != i]
            total += -scores[i, partner] + math.log(sum(math.exp(scores[i, k]) for k in others))
        else:
            total += -scores[i, partner]
    return total / n


@given(angles, temperatures, st.booleans())
@settings(max_examples=150, deadline=None)
def test_contrastive_loss_and_slopes_match_numpy(angles_, temperature, push):
    u = on_circle(angles_)
    assert close(cl.loss(u, temperature, push), reference_loss(np.array(u), temperature, push), 1e-9)
    slopes = cl.slopes(u, temperature, push)
    step = 1e-6
    for i in range(len(u)):
        for d in range(2):
            up = np.array(u)
            down = np.array(u)
            up[i, d] += step
            down[i, d] -= step
            slope = (reference_loss(up, temperature, push) - reference_loss(down, temperature, push)) / (2 * step)
            assert close(slopes[i][d], slope, 1e-4)


@given(angles, temperatures)
def test_attention_is_a_softmax_over_the_other_views(angles_, temperature):
    u = on_circle(angles_)
    for i in range(len(u)):
        p = cl.attention(u, i, temperature)
        assert p[i] == 0.0 and close(sum(p), 1.0, 1e-12)
        scores = np.array(u) @ np.array(u[i]) / temperature
        weights = np.exp(scores)
        weights[i] = 0
        assert np.allclose(p, weights / weights.sum(), atol=1e-12)


@given(angles, temperatures, st.booleans(), st.sampled_from([0.1, 0.5]))
def test_a_step_keeps_every_embedding_on_the_circle(angles_, temperature, push, rate):
    u = on_circle(angles_)
    cl.step(u, temperature, push, rate)
    for x, y in u:
        assert close(x * x + y * y, 1.0, 1e-12)


@given(seeds)
@settings(max_examples=60, deadline=None)
def test_contrastive_trace_reports_the_final_similarities(seed):
    input = generated("machine-learning/contrastive-learning", seed)
    events = run_events(cl, input)
    positions = point_positions(events, "embeddings")
    u = np.array([positions[k] for k in range(2 * len(input["items"]))])
    similarity = u @ u.T
    pairs = [similarity[i, i ^ 1] for i in range(len(u))]
    assert close(variables(events)["own pair"], float(np.mean(pairs)), 1e-9)
    if len(input["items"]) > 1:
        others = [max(similarity[i, k] for k in range(len(u)) if k not in (i, i ^ 1)) for i in range(len(u))]
        assert close(variables(events)["nearest other item"], float(np.mean(others)), 1e-9)


def test_contrastive_presets_show_what_they_claim():
    topic = "machine-learning/contrastive-learning"
    clean = run_events(cl, preset(topic, "pairs-separate"))
    warm = run_events(cl, preset(topic, "high-temperature"))
    collapsed = run_events(cl, preset(topic, "no-push-apart"))
    for events in (clean, warm, collapsed):
        assert variables(events)["own pair"] > 0.99
    # Five items spread evenly round the circle are 72 degrees apart.
    assert abs(variables(clean)["nearest other item"] - math.cos(math.radians(72))) < 0.01
    assert "stand apart" in notes(clean)[-1]
    assert variables(clean)["nearest other item"] + 0.2 < variables(warm)["nearest other item"] < 0.9
    assert "crowded" in notes(warm)[-1]
    assert variables(collapsed)["nearest other item"] > 0.99 and "cannot tell items apart" in notes(collapsed)[-1]
    # With the push, the loss falls from every snapshot to the next.
    losses = [y for _, y in series(clean, "loss", "loss")]
    assert losses[-1] < losses[0] and all(b <= a + 1e-9 for a, b in zip(losses, losses[1:]))


# --- message passing in a graph network --------------------------------------------------------------------


def adjacency(spec: dict) -> np.ndarray:
    n = len(spec["nodes"])
    matrix = np.zeros((n, n))
    for u, v in spec["edges"]:
        matrix[u, v] = matrix[v, u] = 1
    return matrix


def reference_rounds(input: dict, rounds: int) -> np.ndarray:
    """The matrix form: H <- tanh(a H + b D^-1 A H + c)."""
    matrix = adjacency(input["graph"])
    degree = matrix.sum(axis=1)
    mean = np.divide(matrix, degree[:, None], out=np.zeros_like(matrix), where=degree[:, None] > 0)
    weights = input["weights"]
    states = np.array(input["features"], dtype=float)
    for _ in range(rounds):
        states = np.tanh(weights["self"] * states + weights["neighbours"] * (mean @ states) + weights["bias"])
    return states


@given(seeds)
@settings(max_examples=150, deadline=None)
def test_message_passing_matches_the_matrix_form(seed):
    input = generated("machine-learning/graph-neural-network", seed)
    events = run_events(gnn, input)
    states = node_values(events, "graph")
    reference = reference_rounds(input, input["rounds"])
    for v in range(len(reference)):
        assert close(states[v], reference[v], 1e-9)
    labels = [gnn.read_out(float(s), input["margin"]) for s in reference]
    safe = all(abs(abs(s) - input["margin"]) > 1e-9 for s in reference)
    if safe:
        assert variables(events)["undecided"] == labels.count(-1)
        assert variables(events)["correct"] == sum(1 for v, label in enumerate(labels) if label == input["truth"][v])


@given(seeds)
@settings(max_examples=100, deadline=None)
def test_detailed_and_quiet_rounds_compute_the_same_states(seed):
    input = generated("machine-learning/graph-neural-network", seed)
    graph = silent_graph(input["graph"])
    layer = gnn.Layer(input["weights"])
    adjacent = gnn.neighbour_lists(graph)
    states = [float(x) for x in input["features"]]
    assert gnn.message_round(graph, adjacent, layer, states, True) == gnn.message_round(graph, adjacent, layer, states, False)


def hops_from(spec: dict, source: int) -> list[float]:
    matrix = adjacency(spec)
    distance = [math.inf] * len(matrix)
    distance[source] = 0
    queue = [source]
    while queue:
        u = queue.pop(0)
        for v in np.flatnonzero(matrix[u]):
            if distance[v] == math.inf:
                distance[v] = distance[u] + 1
                queue.append(int(v))
    return distance


@given(seeds, st.integers(0, 6))
@settings(max_examples=150, deadline=None)
def test_k_rounds_cannot_see_past_k_hops(seed, pick):
    """With one node switched on and no bias, a node more than k hops away is still exactly 0 after k rounds."""
    input = generated("machine-learning/graph-neural-network", seed)
    n = len(input["graph"]["nodes"])
    source = pick % n
    input["features"] = [1 if v == source else 0 for v in range(n)]
    input["weights"]["bias"] = 0
    states = node_values(run_events(gnn, input), "graph")
    distance = hops_from(input["graph"], source)
    for v in range(n):
        if distance[v] > input["rounds"]:
            assert states[v] == 0.0


def test_graph_network_presets_show_what_they_claim():
    topic = "machine-learning/graph-neural-network"
    good = variables(run_events(gnn, preset(topic, "two-communities")))
    assert (good["correct"], good["undecided"]) == (8, 0)
    short = run_events(gnn, preset(topic, "out-of-reach"))
    states = node_values(short, "graph")
    assert [states[v] == 0.0 for v in range(8)] == [False] * 4 + [True] * 4  # three rounds reach three hops
    assert variables(short)["undecided"] == 4
    smooth = run_events(gnn, preset(topic, "over-smoothing"))
    assert variables(smooth)["correct"] < 8 and variables(smooth)["undecided"] == 0
    assert variables(smooth)["spread"] < variables(run_events(gnn, preset(topic, "two-communities")))["spread"] / 4
    assert all(s > 0 for s in node_values(smooth, "graph").values())  # one community's sign has taken over
    # The same graph and weights as the good run: only the number of rounds differs.
    a = preset(topic, "two-communities")
    b = preset(topic, "over-smoothing")
    assert (a["graph"], a["weights"], a["features"]) == (b["graph"], b["weights"], b["features"]) and a["rounds"] < b["rounds"]


# --- calibration and temperature scaling -------------------------------------------------------------------


def predictions(input: dict) -> tuple[list[float], list[bool]]:
    return cal.make_predictions(Prng(input["seed"]), input["count"], input["max_margin"], input["rule"])


def reference_ece(scores: list[float], right: list[bool], temperature: float, count: int) -> float:
    confidence = 1 / (1 + np.exp(-np.array(scores) / temperature))
    correct = np.array(right, dtype=float)
    index = np.minimum(count - 1, np.floor((confidence - 0.5) * 2 * count).astype(int))
    total = 0.0
    for b in range(count):
        inside = index == b
        if inside.any():
            total += inside.sum() * abs(correct[inside].mean() - confidence[inside].mean())
    return total / len(scores)


def reference_loss_at(scores: list[float], right: list[bool], temperature: float) -> float:
    z = np.array(scores) / temperature
    signed = np.where(np.array(right), z, -z)
    return float(np.mean(np.logaddexp(0, -signed)))


@given(seeds)
@settings(max_examples=150, deadline=None)
def test_calibration_numbers_match_numpy(seed):
    input = generated("machine-learning/calibration", seed)
    scores, right = predictions(input)
    reported = variables(run_events(cal, input))
    assert close(reported["loss before"], reference_loss_at(scores, right, 1.0), 1e-9)
    assert close(reported["loss after"], reference_loss_at(scores, right, reported["temperature"]), 1e-9)
    assert close(reported["ECE before"], reference_ece(scores, right, 1.0, input["bins"]), 1e-9)
    for temperature in (0.3, 1.0, 2.5):
        bins = cal.Bins(scores, right, temperature, input["bins"])
        assert sum(bins.count) == input["count"] and sum(bins.right) == sum(right)
        # A confidence within rounding of a bin edge may fall either side; skip those rare inputs.
        confidence = 1 / (1 + np.exp(-np.array(scores) / temperature))
        edge = (confidence - 0.5) * 2 * input["bins"]
        if np.all(np.abs(edge - np.round(edge)) > 1e-9):
            assert close(bins.expected_calibration_error(), reference_ece(scores, right, temperature, input["bins"]), 1e-9)


@given(seeds)
@settings(max_examples=150, deadline=None)
def test_fitted_temperature_is_the_best_in_the_search_range(seed):
    input = generated("machine-learning/calibration", seed)
    scores, right = predictions(input)
    reported = variables(run_events(cal, input))
    low, high = input["search"]["low"], input["search"]["high"]
    assert low <= reported["temperature"] <= high
    # The search stops when its bracket is 0.0001 wide, so at an end of the range it stops just short of the end.
    best = min(reference_loss_at(scores, right, t) for t in np.linspace(low + 1e-4, high - 1e-4, 400))
    assert reported["loss after"] <= best + 1e-5


@given(seeds)
@settings(max_examples=60, deadline=None)
def test_the_stand_in_classifier_follows_its_stated_rule(seed):
    input = generated("machine-learning/calibration", seed)
    scores, right = predictions(input)
    prng = Prng(input["seed"])
    for k in range(input["count"]):
        margin = input["max_margin"] * prng.next_double()
        chance = prng.next_double()
        assert right[k] == (chance < 1 / (1 + math.exp(-margin)))
        rule = input["rule"]
        expected = margin * rule["factor"] if rule["kind"] == "scale" else margin * margin / rule["pivot"]
        assert close(scores[k], expected, 1e-12)


def test_calibration_presets_show_what_they_claim():
    topic = "machine-learning/calibration"
    runs = {name: variables(run_events(cal, preset(topic, name))) for name in presets(topic)}
    over, under, fine, twisted = (runs[name] for name in ("overconfident", "underconfident", "calibrated", "two-way"))
    assert over["temperature"] > 2 and over["ECE after"] < over["ECE before"] / 2
    assert under["temperature"] < 0.6 and under["ECE after"] < under["ECE before"] / 2
    assert 0.95 < fine["temperature"] < 1.05 and fine["ECE before"] < 0.03
    # Scaling every score by a factor is undone exactly by a temperature that many times larger.
    assert abs(over["temperature"] / fine["temperature"] - 2.5) < 0.01
    assert abs(under["temperature"] / fine["temperature"] - 0.5) < 0.01
    assert abs(over["loss after"] - fine["loss after"]) < 1e-6 and abs(under["loss after"] - fine["loss after"]) < 1e-6
    # The twisted classifier is under-confident at one end and over-confident at the other: no T repairs it.
    assert twisted["ECE before"] > 0.05 and twisted["ECE after"] > twisted["ECE before"] / 2
    events = run_events(cal, preset(topic, "two-way"))
    gaps = [e["value"] for e in events if e["op"] == "grid.set" and e["id"] == "bins" and e["c"] == 3]
    before = gaps[: len(gaps) // 2]
    assert min(before) < -3 and max(before) > 3
    # The same thousand predictions in all four inputs.
    assert len({(preset(topic, name)["seed"], preset(topic, name)["count"]) for name in presets(topic)}) == 1


# --- superposition -----------------------------------------------------------------------------------------


def toy_model(seed: int, features: int) -> sp.ToyModel:
    prng = Prng(seed)
    model = sp.ToyModel(features, 2, prng, 0.5)
    model.b = [0.3 * prng.next_gaussian() for _ in range(features)]
    return model


def reference_toy_loss(w: np.ndarray, b: np.ndarray, examples: np.ndarray, importance: np.ndarray) -> float:
    rebuilt = np.maximum(examples @ w.T @ w + b, 0)
    return float((importance * (rebuilt - examples) ** 2).sum() / len(examples))


@given(seeds, st.integers(1, 5), st.integers(1, 8), st.sampled_from([0.0, 0.5, 0.8]))
@settings(max_examples=120, deadline=None)
def test_superposition_step_follows_the_slope_of_the_loss(seed, features, count, sparsity):
    model = toy_model(seed, features)
    prng = Prng(seed + 1)
    examples = sp.make_examples(prng, count, features, sparsity)
    importance = [(1 + prng.next_int(5)) / 5 for _ in range(features)]
    w = np.array(model.w)
    b = np.array(model.b)
    x = np.array(examples)
    weight = np.array(importance)
    assert close(model.loss(examples, importance), reference_toy_loss(w, b, x, weight), 1e-9)
    for example in examples:
        assert np.allclose(model.rebuild(example), np.maximum(w.T @ w @ np.array(example) + b, 0), atol=1e-12)
    # Away from the corner of a ReLU the loss is smooth, and a plain step is -rate times its slope.
    assume(np.all(np.abs(x @ w.T @ w + b) > 1e-3))
    rate = 0.01
    model.step(examples, importance, rate, 0.0)
    step = 1e-6
    for k in range(2):
        for i in range(features):
            up = w.copy()
            down = w.copy()
            up[k, i] += step
            down[k, i] -= step
            slope = (reference_toy_loss(up, b, x, weight) - reference_toy_loss(down, b, x, weight)) / (2 * step)
            assert close((w[k, i] - model.w[k][i]) / rate, slope, 1e-4)
    for i in range(features):
        up = b.copy()
        down = b.copy()
        up[i] += step
        down[i] -= step
        slope = (reference_toy_loss(w, up, x, weight) - reference_toy_loss(w, down, x, weight)) / (2 * step)
        assert close((b[i] - model.b[i]) / rate, slope, 1e-4)


@given(seeds, st.sampled_from([0.0, 0.3, 0.8, 1.0]))
def test_examples_are_sparse_as_asked(seed, sparsity):
    examples = np.array(sp.make_examples(Prng(seed), 400, 5, sparsity))
    assert examples.min() >= 0 and examples.max() < 1
    share = float((examples == 0).mean())
    assert abs(share - sparsity) < 0.08
    if sparsity == 1.0:
        assert not examples.any()


@given(seeds)
@settings(max_examples=60, deadline=None)
def test_overlap_table_is_w_transpose_w(seed):
    input = generated("machine-learning/superposition", seed)
    events = run_events(sp, input)
    n = len(input["names"])
    positions = point_positions(events, "directions")
    w = np.array([[positions[i][0] for i in range(n)], [positions[i][1] for i in range(n)]])
    table = table_values(events, "overlap")
    gram = w.T @ w
    for i in range(n):
        for j in range(n):
            assert abs(table[(i, j)] - gram[i, j]) <= 0.005 + 1e-9  # the table rounds to two decimals
    assert variables(events)["features kept"] == int((np.diag(gram) >= 0.25).sum())


def final_directions(events: list[dict], n: int) -> np.ndarray:
    positions = point_positions(events, "directions")
    return np.array([positions[i] for i in range(n)])


def test_superposition_presets_show_what_they_claim():
    topic = "machine-learning/superposition"
    sparse = run_events(sp, preset(topic, "sparse"))
    dense = run_events(sp, preset(topic, "dense"))
    unequal = run_events(sp, preset(topic, "unequal-importance"))
    # Sparse: all five features, as a pentagon. Sorted by angle, neighbours are about 72 degrees apart.
    directions = final_directions(sparse, 5)
    assert variables(sparse)["features kept"] == 5
    turn = np.sort(np.degrees(np.arctan2(directions[:, 1], directions[:, 0])) % 360)
    gaps = np.diff(np.append(turn, turn[0] + 360))
    assert np.all(np.abs(gaps - 72) < 15)
    # Dense: only the two most important features, at right angles; the rest are close to no direction.
    directions = final_directions(dense, 5)
    lengths = np.linalg.norm(directions, axis=1)
    assert variables(dense)["features kept"] == 2
    assert np.all(lengths[:2] > 0.9) and np.all(lengths[2:] < 0.25)
    assert abs(directions[0] @ directions[1]) < 0.05
    # Unequal importance, sparse: the least important feature is dropped, the rest pair off back to back.
    directions = final_directions(unequal, 5)
    lengths = np.linalg.norm(directions, axis=1)
    assert variables(unequal)["features kept"] == 4 and lengths[4] < 0.25
    cosine = directions[0] @ directions[1] / (lengths[0] * lengths[1])
    assert cosine < -0.95
    for events in (sparse, dense, unequal):
        losses = [y for _, y in series(events, "loss", "loss")]
        assert losses[-1] < losses[0]


# --- activation patching -----------------------------------------------------------------------------------


def brute_force(input: dict, values: list[float], patch: dict[int, float]) -> list[float]:
    """The network evaluated straight from the input description, with a dense weight matrix."""
    spec = input["network"]
    n = len(spec["nodes"])
    weight = np.zeros((n, n))
    fed = [False] * n
    for u, v, w in spec["edges"]:
        weight[v, u] += w
        fed[v] = True
    activation = np.zeros(n)
    given = iter(values)
    for v in range(n):
        if not fed[v]:
            activation[v] = next(given)
        else:
            total = weight[v] @ activation
            activation[v] = total if v == n - 1 else max(total, 0.0)
        if v in patch:
            activation[v] = patch[v]
    return activation.tolist()


@given(seeds)
@settings(max_examples=200, deadline=None)
def test_patching_table_matches_brute_force(seed):
    input = generated("machine-learning/activation-patching", seed)
    events = run_events(ap, input)
    n = len(input["network"]["nodes"])
    clean = brute_force(input, input["clean"], {})
    corrupted = brute_force(input, input["corrupted"], {})
    reported = variables(events)
    assert close(reported["clean output"], clean[-1], 1e-12) and close(reported["corrupted output"], corrupted[-1], 1e-12)
    # Whatever was patched in between, the picture ends showing the corrupted run again.
    assert [node_values(events, "network")[v] for v in range(n)] == corrupted
    table = table_values(events, "patching")
    if clean[-1] == corrupted[-1]:
        assert "no difference" in notes(events)[-1] and not any(c >= 2 for _, c in table)
        return
    fed = {v for _, v, _ in input["network"]["edges"]}
    components = [v for v in range(n - 1) if v in fed]
    groups = [[v] for v in components] + input["together"]
    for row, units in enumerate(groups):
        patched = brute_force(input, input["corrupted"], {v: clean[v] for v in units})
        assert close(table[(row, 2)], patched[-1], 1e-12)
        share = (patched[-1] - corrupted[-1]) / (clean[-1] - corrupted[-1]) * 100
        assert abs(table[(row, 3)] - share) <= 0.5 + 1e-9
    for row, v in enumerate(components):
        assert table[(row, 0)] == clean[v] and table[(row, 1)] == corrupted[v]


@given(seeds)
@settings(max_examples=100, deadline=None)
def test_patching_a_unit_with_its_own_value_changes_nothing(seed):
    input = generated("machine-learning/activation-patching", seed)
    network = ap.Network(silent_graph(input["network"]))
    corrupted = network.run(input["corrupted"], {})
    assert corrupted == brute_force(input, input["corrupted"], {})
    for v in network.components():
        assert network.run(input["corrupted"], {v: corrupted[v]}) == corrupted
    # Patching every component at once leaves only the direct input-to-output edges to differ.
    clean = network.run(input["clean"], {})
    everything = network.run(input["corrupted"], {v: clean[v] for v in network.components()})
    direct = any(u in network.inputs for u, _ in network.incoming[network.output])
    if not direct:
        assert everything[network.output] == clean[network.output]


def restored(events: list[dict], input: dict) -> dict[str, int]:
    rows = next(e for e in events if e["op"] == "grid.new" and e["id"] == "patching")["row_labels"]
    table = table_values(events, "patching")
    return {rows[r]: table[(r, 3)] for r in range(len(rows))}


def test_patching_presets_show_what_they_claim():
    topic = "machine-learning/activation-patching"
    one = preset(topic, "one-pathway")
    assert restored(run_events(ap, one), one) == {"h1": 100, "h2": 0, "h3": 0, "m": 100}
    other = preset(topic, "other-input")
    assert restored(run_events(ap, other), other) == {"h1": 0, "h2": 100, "h3": 0, "m": 100}
    assert one["network"] == other["network"]  # the same network: which unit matters depends on the inputs
    pair = preset(topic, "redundant-pair")
    events = run_events(ap, pair)
    assert restored(events, pair) == {"h1": 100, "h2": 100, "s": 100, "h1+h2": 100}
    assert "add up to 200%" in notes(events)[-1]
    both = preset(topic, "needs-both")
    events = run_events(ap, both)
    assert restored(events, both) == {"h1": 0, "h2": 0, "g": 100, "h1+h2": 100}
    assert "add up to 0%" in notes(events)[-1]
