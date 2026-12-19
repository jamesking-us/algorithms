"""Online softmax, the paged key-value cache, state-space models, preference learning, product quantization,
PPO clipping and Dyna-Q, each checked against an independent computation or a property that must hold."""

import io
import json
import math
import re
from pathlib import Path

import numpy as np
from hypothesis import assume, given, settings
from hypothesis import strategies as st

from algoviz import Prng, Tracer
from fuzzing import GENERATORS
from topics.game_search import dyna_q as dq
from topics.game_search import ppo_clipping as ppo
from topics.language_models import online_softmax as osm
from topics.language_models import paged_kv_cache as paged
from topics.language_models import preference_learning as pref
from topics.language_models import product_quantization as pq
from topics.language_models import state_space_model as ssm

CATALOG = Path(__file__).resolve().parents[3] / "catalog"
MODULES = {
    "language-models/online-softmax": osm,
    "language-models/paged-kv-cache": paged,
    "language-models/state-space-model": ssm,
    "language-models/preference-learning": pref,
    "language-models/product-quantization": pq,
    "game-search/ppo-clipping": ppo,
    "game-search/dyna-q": dq,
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


def notes(events: list[dict]) -> list[str]:
    return [e["text"] for e in events if e["op"] == "note"]


def last_var(events: list[dict], name: str):
    values = [e["value"] for e in events if e["op"] == "var" and e["name"] == name]
    return values[-1] if values else None


def table_values(events: list[dict], id: str) -> dict[tuple[int, int], float]:
    """The numbers a table holds at the end of the run."""
    cells = {}
    for e in events:
        if e["op"] == "grid.set" and e["id"] == id:
            if e["value"] is None:
                cells.pop((e["r"], e["c"]), None)
            else:
                cells[(e["r"], e["c"])] = e["value"]
    return cells


def table_texts(events: list[dict], id: str) -> dict[tuple[int, int], str]:
    """The texts a table holds at the end of the run."""
    cells = {}
    for e in events:
        if e["op"] == "grid.text" and e["id"] == id:
            cells[(e["r"], e["c"])] = e["text"]
        if e["op"] == "grid.set" and e["id"] == id:
            cells.pop((e["r"], e["c"]), None)
    return cells


def plotted(events: list[dict], id: str, series: str) -> list[tuple[float, float]]:
    return [(e["x"], e["y"]) for e in events if e["op"] == "plot.add" and e["id"] == id and e["series"] == series]


def close(a: float, b: float, tolerance: float = 1e-9) -> bool:
    return abs(a - b) <= tolerance * max(1.0, abs(a), abs(b))


def test_every_preset_is_short_enough_to_watch():
    for topic, module in MODULES.items():
        listed = presets(topic)
        assert 3 <= len(listed) <= 4, topic
        for name in listed:
            assert 30 <= len(run_events(module, preset(topic, name))) <= 500, (topic, name)


def test_generators_produce_runnable_inputs():
    for topic, module in MODULES.items():
        for seed in range(20):
            assert len(run_events(module, generated(topic, seed))) > 0


# --- online softmax ----------------------------------------------------------------------------------------


@settings(max_examples=200, deadline=None)
@given(seeds)
def test_one_pass_gives_the_softmax_and_the_attention_output(seed):
    input = generated("language-models/online-softmax", seed)
    scores = np.array(input["scores"], dtype=float)
    values = np.array(input["values"], dtype=float)
    weights = np.exp(scores - scores.max())
    probabilities = weights / weights.sum()
    output = probabilities @ values
    events = run_events(osm, input)
    running = table_values(events, "running")
    last = max(r for r, _ in running)
    assert close(running[(last, osm.OUT1)], output[0]) and close(running[(last, osm.OUT2)], output[1])
    shown = table_values(events, "values")
    for i in range(len(scores)):
        assert close(shown[(i, 2)], probabilities[i])
    # A rescale happens exactly when a tile after the first holds a new maximum.
    tile = input["tile"]
    expected = 0
    best = max(input["scores"][:tile])
    for start in range(tile, len(scores), tile):
        if max(input["scores"][start:start + tile]) > best:
            expected += 1
            best = max(input["scores"][start:start + tile])
    assert last_var(events, "rescales") == expected
    assert "equal to 12 decimal places" in notes(events)[-1]


def test_online_softmax_presets_show_what_their_titles_say():
    topic = "language-models/online-softmax"
    assert last_var(run_events(osm, preset(topic, "increasing")), "rescales") == 2
    assert last_var(run_events(osm, preset(topic, "largest-first")), "rescales") == 0
    assert last_var(run_events(osm, preset(topic, "tile-of-one")), "rescales") == 3
    said = notes(run_events(osm, preset(topic, "huge-score")))
    assert "overflows to infinity" in said[0] and "0 in a double" in said[1]


# --- paged key-value cache ---------------------------------------------------------------------------------


@settings(max_examples=200, deadline=None)
@given(seeds)
def test_block_tables_always_lead_to_the_right_tokens(seed):
    input = generated("language-models/paged-kv-cache", seed)
    size = input["page_size"]
    rows = {request["name"]: r for r, request in enumerate(input["requests"])}
    texts = {request["name"]: request["prompt"].split() + request["reply"].split() for request in input["requests"]}
    events = run_events(paged, input)
    slots: dict[tuple[int, int], str] = {}  # what each slot of each page shows
    blocks: dict[tuple[int, int], int] = {}  # the block tables
    free = 0
    done = set()
    for e in events:
        if e["op"] == "grid.text" and e["id"] == "pages" and e["c"] < size:
            slots[(e["r"], e["c"])] = e["text"]
        elif e["op"] == "grid.set" and e["id"] == "pages" and e["value"] is None and e["c"] < size:
            slots.pop((e["r"], e["c"]), None)
        elif e["op"] == "grid.set" and e["id"] == "block tables":
            if e["value"] is None:
                blocks.pop((e["r"], e["c"]), None)
            else:
                blocks[(e["r"], e["c"])] = e["value"]
        elif e["op"] == "seq.push_back" and e["id"] == "free pages":
            free += 1
        elif e["op"] == "seq.pop_front" and e["id"] == "free pages":
            free -= 1
        elif e["op"] == "note" and " is done: " in e["text"]:
            name = e["text"].split(" ")[0]
            text = texts[name]
            pages = (len(text) + size - 1) // size
            assert e["text"] == (f"{name} is done: {len(text)} tokens in {pages} page(s), "
                                 f"{pages * size - len(text)} slot(s) unused. A contiguous reservation of "
                                 f"{input['max_length']} would leave {input['max_length'] - len(text)} unused")
            # Reading the request's positions through its block table gives back its prompt and reply.
            read = [slots[(blocks[(rows[name], i // size)], i % size)] for i in range(len(text))]
            assert read == text
            done.add(name)
    assert done == set(rows)
    assert free == input["pages"] and not blocks and not slots
    pool = input["pages"] * size
    for _, used in plotted(events, "memory", "paged"):
        assert used % size == 0 and 0 <= used <= pool
    for (_, tokens), (_, contiguous) in zip(plotted(events, "memory", "tokens"), plotted(events, "memory", "contiguous")):
        assert tokens <= contiguous


def test_paged_presets_show_what_their_titles_say():
    topic = "language-models/paged-kv-cache"
    said = notes(run_events(paged, preset(topic, "shared-prefix")))
    assert any("shares 2 page(s)" in text for text in said)
    assert any(text.startswith("Copy on write") for text in said)
    said = notes(run_events(paged, preset(topic, "out-of-pages")))
    assert any("is evicted" in text for text in said) and any(" waits: " in text for text in said)


# --- state-space models ------------------------------------------------------------------------------------


def sigmoid(z: float) -> float:
    return 1.0 / (1.0 + math.exp(-z))


def features(text: str) -> tuple[bool, bool, int]:
    star = text.startswith("*")
    wipe = text == "x"
    value = int(text[1:]) if star else (0 if wipe or text == "?" else int(text))
    return star, wipe, value


@settings(max_examples=200, deadline=None)
@given(seeds)
def test_every_channel_follows_its_recurrence(seed):
    input = generated("language-models/state-space-model", seed)
    tokens = [features(text) for text in input["tokens"].split() if text != "?"]
    events = run_events(ssm, input)
    for a in input["decays"]:
        # h after token T is the sum over starred tokens t of a^(T - t) times the value.
        points = plotted(events, "memory", f"a={ssm.decimal(a)}")
        assert len(points) == len(tokens)
        for T in range(len(tokens)):
            expected = sum(a ** (T - t) * tokens[t][2] for t in range(T + 1) if tokens[t][0])
            assert close(points[T][1], expected)
    if input["selective"]:
        keep, write = input["keep_gate"], input["write_gate"]
        a = [sigmoid(keep[0] + keep[1] * s + keep[2] * w) for s, w, _ in tokens]
        b = [sigmoid(write[0] + write[1] * s + write[2] * w) for s, w, _ in tokens]
        points = plotted(events, "memory", "selective")
        for T in range(len(tokens)):
            expected = sum(b[t] * tokens[t][2] * math.prod(a[t + 1:T + 1]) for t in range(T + 1))
            assert abs(points[T][1] - expected) <= 1e-9 * max(1.0, abs(expected))
    if input["attention"]:
        star = np.array([input["star_score"] if s else 0.0 for s, _, _ in tokens])
        weights = np.exp(star - star.max())
        expected = float(weights @ np.array([v for _, _, v in tokens], dtype=float) / weights.sum())
        said = [text for text in notes(events) if text.startswith("Attention")][0]
        answered = float(re.search(r"answers (-?[0-9.]+)", said).group(1))
        assert abs(answered - expected) <= 0.0051


@settings(max_examples=200, deadline=None)
@given(seeds)
def test_the_lessons_gates_recall_the_marked_value(seed):
    """With the gates of the lesson's inputs, the selective channel answers right for any sequence of up to 26
    tokens: a write replaces the state almost entirely, a wipe empties it, and other tokens barely touch it."""
    input = generated("language-models/state-space-model", seed)
    input.update(selective=True, keep_gate=[8, -16, -16], write_gate=[-8, 16, 0])
    said = [text for text in notes(run_events(ssm, input)) if text.startswith("selective answers")]
    assert len(said) == 1 and ": right," in said[0]


# --- preference learning -----------------------------------------------------------------------------------


def labelled(input: dict) -> list[tuple[int, int]]:
    """The pairs the scripted labeller gives, replayed from the same seed."""
    prng = Prng(input["seed"])
    quality = [a["quality"] for a in input["answers"]]
    length = [a["length"] for a in input["answers"]]
    n = len(quality)
    pairs = []
    for _ in range(input["comparisons"]):
        i = prng.next_int(n)
        j = prng.next_int(n - 1)
        j = j + 1 if j >= i else j
        gap = quality[i] + input["length_bias"] * length[i] - quality[j] - input["length_bias"] * length[j]
        gap += input["noise"] * prng.next_gaussian()
        pairs.append((i, j) if gap > 0 else (j, i))
    return pairs


def log_likelihood_gradient(scores: np.ndarray, pairs: list[tuple[int, int]], scale: float, anchor: np.ndarray) -> np.ndarray:
    """The gradient of the mean of log sigmoid(scale * ((s_w - s_l) - (anchor_w - anchor_l))), by central
    differences: Bradley-Terry with scale 1 and anchor 0, DPO with scale beta and the reference as anchor."""

    def objective(s: np.ndarray) -> float:
        return sum(-math.log1p(math.exp(-scale * ((s[w] - s[l]) - (anchor[w] - anchor[l])))) for w, l in pairs) / len(pairs)

    gradient = np.zeros(len(scores))
    for k in range(len(scores)):
        step = np.zeros(len(scores))
        step[k] = 1e-6
        gradient[k] = (objective(scores + step) - objective(scores - step)) / 2e-6
    return gradient


@settings(max_examples=100, deadline=None)
@given(seeds)
def test_reward_model_and_dpo_climb_their_likelihoods(seed):
    input = generated("language-models/preference-learning", seed)
    n = len(input["answers"])
    events = run_events(pref, input)
    pairs = labelled(input)
    wins = table_values(events, "wins")
    for i in range(n):
        for j in range(n):
            assert wins.get((i, j), 0) == sum(1 for p in pairs if p == (i, j))
    # Replay both trainings with the gradient taken numerically from the objectives themselves.
    reward = np.zeros(n)
    for _ in range(input["epochs"]):
        reward = reward + input["rate"] * log_likelihood_gradient(reward, pairs, 1.0, np.zeros(n))
    shown = table_values(events, "answers")
    for k in range(n):
        assert abs(shown[(k, pref.REWARD)] - reward[k]) <= 1e-5 * max(1.0, abs(reward[k]))
    reference = np.array(input["reference"], dtype=float)
    for b, beta in enumerate(input["betas"]):
        logits = reference.copy()
        for _ in range(min(input["dpo_epochs"], 40)):
            logits = logits + input["dpo_rate"] * log_likelihood_gradient(logits, pairs, beta, reference)
        if input["dpo_epochs"] <= 40:
            policy = np.exp(logits - logits.max())
            policy /= policy.sum()
            for k in range(n):
                assert abs(shown[(k, pref.REFERENCE + 1 + b)] - policy[k]) <= 1e-6


# --- product quantization ----------------------------------------------------------------------------------


def drawn(input: dict) -> tuple[np.ndarray, np.ndarray]:
    """The vectors and the query, drawn again in the same order from the same seed."""
    prng = Prng(input["seed"])
    dims = input["dims"]
    centres = [[1.0 + 8.0 * prng.next_double() for _ in range(dims)] for _ in range(input["clusters"])]

    def one() -> list[float]:
        if input["data"] == "clustered":
            centre = centres[prng.next_int(len(centres))]
            return [centre[k] + input["spread"] * prng.next_gaussian() for k in range(dims)]
        return [10.0 * prng.next_double() for _ in range(dims)]

    vectors = [one() for _ in range(input["count"])]
    return np.array(vectors), np.array(one())


@settings(max_examples=200, deadline=None)
@given(seeds)
def test_exact_ranking_and_lookup_distances(seed):
    input = generated("language-models/product-quantization", seed)
    vectors, query = drawn(input)
    count, parts, k = input["count"], input["parts"], input["centroids"]
    events = run_events(pq, input)
    stored = table_values(events, "codes")
    exact = ((vectors - query) ** 2).sum(axis=1)
    for i in range(count):
        assert close(stored[(i, parts + 1)], exact[i])
    # The approximate distance is the sum of the looked-up distances from the query to each part's centroid.
    lookup = table_values(events, "query to centroids")
    for i in range(count):
        assert close(stored[(i, parts)], sum(lookup[(m, int(stored[(i, m)]))] for m in range(parts)))
        assert all(0 <= stored[(i, m)] < k for m in range(parts))
    nearest = table_texts(events, "nearest")
    order = np.argsort(exact, kind="stable")
    assert [nearest[(r, 0)] for r in range(input["top"])] == [f"v{i + 1}" for i in order[: input["top"]]]
    approximate = np.array([stored[(i, parts)] for i in range(count)])
    order = np.argsort(approximate, kind="stable")
    assert [nearest[(r, 1)] for r in range(input["top"])] == [f"v{i + 1}" for i in order[: input["top"]]]


@settings(max_examples=200, deadline=None)
@given(seeds)
def test_lloyd_leaves_every_centroid_at_the_mean_of_its_points(seed):
    input = generated("language-models/product-quantization", seed)
    vectors, _ = drawn(input)
    count, k = input["count"], input["centroids"]
    events = run_events(pq, input)
    position: dict[int, tuple[float, float]] = {}
    group = [-1] * count
    for e in events:
        if e["op"] == "plane.add" and e["id"] == "part 1":
            position[e["point"]] = (e["x"], e["y"])
        if e["op"] == "plane.move" and e["id"] == "part 1":
            position[e["point"]] = (e["x"], e["y"])
        if e["op"] == "plane.group" and e["id"] == "part 1":
            group[e["point"]] = e["group"]
    stored = table_values(events, "codes")
    assert group == [int(stored[(i, 0)]) for i in range(count)]
    width = input["dims"] // input["parts"]
    for c in range(k):
        members = [i for i in range(count) if group[i] == c]
        if members:
            mean = vectors[members, :width].mean(axis=0)
            centroid = position[count + 1 + c]  # the points, the query, then the centroids
            assert abs(centroid[0] - mean[0]) <= 1e-9 and abs(centroid[1] - mean[1]) <= 1e-9


# --- PPO clipping ------------------------------------------------------------------------------------------


def surrogate(preference: np.ndarray, arms: list[int], advantages: list[float], old: np.ndarray,
              epsilon: float | None) -> float:
    """PPO's objective: the mean over the batch of min(ratio * A, clip(ratio, 1 - eps, 1 + eps) * A)."""
    policy = np.exp(preference - preference.max())
    policy /= policy.sum()
    total = 0.0
    for arm, advantage in zip(arms, advantages):
        ratio = policy[arm] / old[arm]
        if epsilon is None:
            total += ratio * advantage
        else:
            total += min(ratio * advantage, min(max(ratio, 1 - epsilon), 1 + epsilon) * advantage)
    return total / len(arms)


@settings(max_examples=300, deadline=None)
@given(st.integers(2, 4), st.integers(1, 8), st.sampled_from([None, 0.05, 0.2, 1.0]), seeds)
def test_an_epoch_climbs_the_gradient_of_the_clipped_objective(arms_count, size, epsilon, seed):
    prng = Prng(seed)
    preference = np.array([prng.next_gaussian() for _ in range(arms_count)])
    old_preference = preference + np.array([0.5 * prng.next_gaussian() for _ in range(arms_count)])
    old = np.exp(old_preference - old_preference.max())
    old /= old.sum()
    arms = [prng.next_int(arms_count) for _ in range(size)]
    advantages = [prng.next_gaussian() for _ in range(size)]
    policy = np.exp(preference - preference.max())
    policy /= policy.sum()
    if epsilon is not None:  # the objective has a corner where a ratio meets the band's edge
        for arm in arms:
            ratio = policy[arm] / old[arm]
            assume(abs(ratio - (1 + epsilon)) > 1e-4 and abs(ratio - (1 - epsilon)) > 1e-4)
    learner = ppo.Learner([0.0] * arms_count, 0.0, epsilon, 1.0, Prng(0))
    learner.preference = list(preference)
    learner.epoch(arms, advantages, list(old))
    step = np.array(learner.preference) - preference
    for k in range(arms_count):
        nudge = np.zeros(arms_count)
        nudge[k] = 1e-6
        numeric = (surrogate(preference + nudge, arms, advantages, old, epsilon)
                   - surrogate(preference - nudge, arms, advantages, old, epsilon)) / 2e-6
        assert abs(step[k] - numeric) <= 1e-6


@settings(max_examples=100, deadline=None)
@given(seeds)
def test_the_batch_table_and_the_charts_agree_with_the_policy(seed):
    input = generated("game-search/ppo-clipping", seed)
    means = [arm["mean"] for arm in input["arms"]]
    events = run_events(ppo, input)
    for run in input["runs"]:
        points = plotted(events, "return", run["name"])
        assert len(points) == input["iterations"] + 1
        assert close(points[0][1], sum(means) / len(means))  # the policy starts uniform
        assert all(y <= max(means) + 1e-9 and y >= min(means) - 1e-9 for _, y in points)
    shown = table_values(events, "batch")
    for arm in range(len(means)):
        assert close(shown[(arm, ppo.RATIO)], shown[(arm, ppo.NEW)] / shown[(arm, ppo.OLD)])
    assert sum(shown[(arm, ppo.TAKEN)] for arm in range(len(means))) == input["batch"]


def test_ppo_presets_show_what_their_titles_say():
    said = notes(run_events(ppo, preset("game-search/ppo-clipping", "unclipped-collapses")))
    assert said[0].startswith("unclipped: expected reward 1.07") and said[1].startswith("clip 0.2: expected reward 2.97")


# --- Dyna-Q ------------------------------------------------------------------------------------------------


def distances(cells: list[str], blocked: set[tuple[int, int]], source: tuple[int, int]) -> dict[tuple[int, int], int]:
    """Moves from `source` to every reachable cell, by breadth-first search."""
    rows, cols = len(cells), len(cells[0])
    found = {source: 0}
    frontier = [source]
    while frontier:
        later = []
        for r, c in frontier:
            for dr, dc in ((-1, 0), (0, 1), (1, 0), (0, -1)):
                cell = (r + dr, c + dc)
                if 0 <= cell[0] < rows and 0 <= cell[1] < cols and cells[cell[0]][cell[1]] == "." \
                        and cell not in blocked and cell not in found:
                    found[cell] = found[(r, c)] + 1
                    later.append(cell)
        frontier = later
    return found


@settings(max_examples=150, deadline=None)
@given(seeds)
def test_episodes_and_model_respect_the_maze(seed):
    input = generated("game-search/dyna-q", seed)
    input["change"] = None
    cells = input["maze"]["cells"]
    blocked = {tuple(cell) for cell in input["closed"]}
    shortest = distances(cells, blocked, tuple(input["start"]))[tuple(input["goal"])]
    events = run_events(dq, input)
    assert [e["y"] for e in events if e["op"] == "plot.reference"] == [shortest]
    for n in input["planning"]:
        for _, steps in plotted(events, "steps per episode", f"n = {n}"):
            assert shortest <= steps <= input["max_steps"]
    for text in notes(events):
        found = re.search(r"reach the goal in (\d+) moves", text)
        if found:
            assert int(found.group(1)) >= shortest
    # Every entry of the drawn model says where that move really leads.
    rows, cols = len(cells), len(cells[0])
    labels = [e["label"] for e in events if e["op"] == "grid.add_row" and e["id"] == "model"]
    for (r, c), text in table_texts(events, "model").items():
        row, col = map(int, labels[r].split(","))
        to = (row + dq.ROW_STEP[c], col + dq.COL_STEP[c])
        inside = 0 <= to[0] < rows and 0 <= to[1] < cols and cells[to[0]][to[1]] == "." and to not in blocked
        assert text == (f"{to[0]},{to[1]}" if inside else "stays")


@settings(max_examples=150, deadline=None)
@given(seeds)
def test_q_values_never_exceed_the_optimal_ones(seed):
    """From zero, with a step size at most 1 and a world that never changes, Q-learning (and Dyna-Q's replays
    of real moves) can only climb towards the optimal values: gamma^(d - 1) for a move that leaves the agent d
    moves from the goal, 1 for a move into it."""
    input = generated("game-search/dyna-q", seed)
    cells = input["maze"]["cells"]
    blocked = {tuple(cell) for cell in input["closed"]}
    goal = tuple(input["goal"])
    away = distances(cells, blocked, goal)  # moves are reversible, so this is the distance to the goal too
    quiet = Tracer.none()
    grid = quiet.grid("maze", input["maze"])
    maze = dq.Maze(grid, grid.cell(*input["start"]), grid.cell(*goal), [grid.cell(r, c) for r, c in input["closed"]])
    gamma = input["gamma"]
    for n in input["planning"]:
        agent = dq.Agent(maze, n, input["alpha"], gamma, input["epsilon"], Prng(input["seed"]))
        for _ in range(input["episodes"]):
            agent.episode(input["max_steps"])
        for cell in range(grid.size()):
            for move in range(4):
                _, after = maze.step(cell, move)
                place = (grid.row(after), grid.col(after))
                best = 0.0 if place not in away else (1.0 if place == goal else gamma ** away[place])
                assert agent.q[cell][move] <= best + 1e-12


def test_dyna_q_presets_show_what_their_titles_say():
    events = run_events(dq, preset("game-search/dyna-q", "no-planning"))
    first = {n: plotted(events, "steps per episode", f"n = {n}")[0][1] for n in (0, 5, 50)}
    assert first[50] < first[5] < first[0]
    said = notes(run_events(dq, preset("game-search/dyna-q", "maze-changes")))
    assert said[1].endswith("never reach the goal") and said[3].endswith("reach the goal in 9 moves")
