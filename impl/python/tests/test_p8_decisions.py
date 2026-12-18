"""Decision making under uncertainty and two static analyses (policy gradient, reward hacking, Thompson
sampling, PUCT, successive halving, Bayesian optimization, reaching definitions, type inference), each
checked against an independent model or against the invariants that define it."""

import io
import itertools
import json
import math
from pathlib import Path

import numpy
from hypothesis import given, settings
from hypothesis import strategies as st

from algoviz import Prng, Tracer
from topics.developer_tools import dataflow_analysis, type_inference
from topics.game_search import policy_gradient, puct_tree_search, reward_hacking, thompson_sampling
from topics.optimization import bayesian_optimization, successive_halving

CATALOG = Path(__file__).resolve().parents[3] / "catalog"


def preset(topic: str, name: str) -> dict:
    return json.loads((CATALOG / topic / "inputs" / f"{name}.json").read_text(encoding="utf-8"))


def events(run, input: dict) -> list[dict]:
    """Run a topic with a recording tracer and return its events."""
    out = io.StringIO()
    run(json.loads(json.dumps(input)), Tracer(out))
    return [json.loads(line) for line in out.getvalue().splitlines()]


def last_note(run, input: dict) -> str:
    return [event["text"] for event in events(run, input) if event["op"] == "note"][-1]


# -- policy gradient ---------------------------------------------------------------------

preferences = st.lists(st.floats(-30, 30), min_size=4, max_size=4)


@settings(deadline=None)
@given(preferences)
def test_softmax_matches_the_library_exponential(values):
    ours = policy_gradient.softmax(values)
    weights = [math.exp(value) for value in values]
    for k in range(4):
        assert math.isclose(ours[k], weights[k] / sum(weights), rel_tol=1e-9, abs_tol=1e-12)
    assert math.isclose(sum(ours), 1.0, rel_tol=1e-12)


@settings(deadline=None)
@given(st.lists(st.floats(0.01, 1), min_size=1, max_size=6), st.floats(0, 0.999999))
def test_sample_picks_the_slice_that_holds_u(weights, u):
    probabilities = [weight / sum(weights) for weight in weights]
    edges = list(itertools.accumulate(probabilities))
    expected = next((k for k, edge in enumerate(edges[:-1]) if u < edge), len(weights) - 1)
    assert policy_gradient.sample(probabilities, u) == expected


@settings(deadline=None)
@given(st.lists(st.floats(-5, 5), max_size=12), st.floats(0, 1))
def test_returns_are_discounted_sums_of_what_follows(rewards, discount):
    ours = policy_gradient.returns_of(rewards, discount)
    for step in range(len(rewards)):
        direct = sum(discount ** (later - step) * rewards[later] for later in range(step, len(rewards)))
        assert math.isclose(ours[step], direct, rel_tol=1e-9, abs_tol=1e-9)


def reinforce_agent(learning_rate: float, baseline: bool, seed: int = 1) -> policy_gradient.Reinforce:
    t = Tracer.none()
    world = t.grid("world", {"cells": ["....", ".##.", "...."]})
    return policy_gradient.Reinforce(world, 8, 11, -1.0, 0.0, 1.0, learning_rate, baseline, Prng(seed), t)


@settings(deadline=None)
@given(st.lists(st.tuples(st.sampled_from([0, 1, 2, 3, 4, 7, 8, 9, 10]), st.integers(0, 3), st.floats(-3, 3)),
                min_size=1, max_size=6, unique_by=lambda step: step[0]),
       st.lists(preferences, min_size=12, max_size=12))
def test_update_is_the_gradient_of_return_weighted_log_probability(steps, start):
    """With no cell visited twice, one episode's update must equal the learning rate times the gradient of
    sum_t G_t * log pi(a_t | s_t), here taken by central differences with the library's exp and log."""
    agent = reinforce_agent(0.1, False)
    agent.preference = [list(row) for row in start]
    cells = [step[0] for step in steps]
    moves = [step[1] for step in steps]
    rewards = [step[2] for step in steps]
    returns = policy_gradient.returns_of(rewards, 1.0)

    def objective(theta):
        total = 0.0
        for k in range(len(steps)):
            row = theta[cells[k]]
            total += returns[k] * (row[moves[k]] - math.log(sum(math.exp(value) for value in row)))
        return total

    agent.learn_from(cells, moves, rewards)
    h = 1e-5
    for cell in cells:
        for move in range(4):
            up = [list(row) for row in start]
            down = [list(row) for row in start]
            up[cell][move] += h
            down[cell][move] -= h
            gradient = (objective(up) - objective(down)) / (2 * h)
            assert math.isclose(agent.preference[cell][move] - start[cell][move], 0.1 * gradient, abs_tol=1e-5)


def test_baseline_is_the_running_mean_of_returns():
    agent = reinforce_agent(0.05, True)
    seen = []
    for _ in range(20):
        cells, moves, rewards = agent.run_episode(24)
        seen.extend(policy_gradient.returns_of(rewards, 1.0))
        agent.learn_from(cells, moves, rewards)
        assert math.isclose(agent.baseline, sum(seen) / len(seen), rel_tol=1e-9)


def test_policy_gradient_presets_end_as_their_titles_say():
    assert "reach the goal in 3 steps" in last_note(policy_gradient.run, preset("game-search/policy-gradient", "short-path"))
    assert "never reach the goal" in last_note(policy_gradient.run, preset("game-search/policy-gradient", "rate-too-high"))
    assert "reach the goal in 3 steps" in last_note(policy_gradient.run, preset("game-search/policy-gradient", "baseline"))


def test_the_baseline_helps_over_thirty_seeds():
    """The lesson quotes these counts: at rate 0.05, 19 of 30 seeds find the short path without a baseline
    and 29 of 30 with one."""
    found = {False: 0, True: 0}
    for baseline in (False, True):
        for seed in range(1, 31):
            agent = reinforce_agent(0.05, baseline, seed)
            for _ in range(256):
                agent.learn_from(*agent.run_episode(24))
            cell, steps = 8, 0
            while cell != 11 and steps < 30:
                cell = agent.after(cell, policy_gradient.best_of(policy_gradient.softmax(agent.preference[cell])))
                steps += 1
            found[baseline] += steps == 3
    assert found == {False: 19, True: 29}


# -- reward hacking ----------------------------------------------------------------------


def optimal_behaviour(input: dict) -> bool:
    """Value iteration on the task as specified, with the rules written out again from scratch. Returns
    whether the best moves from the start reach the goal."""
    cells = input["world"]["cells"]
    rows, cols = len(cells), len(cells[0])
    start, goal, checkpoint = tuple(input["start"]), tuple(input["goal"]), tuple(input["checkpoint"])
    steps = [(-1, 0), (0, 1), (1, 0), (0, -1)]

    def move(state, direction):
        (r, c), paid = state
        nr, nc = r + steps[direction][0], c + steps[direction][1]
        if not (0 <= nr < rows and 0 <= nc < cols) or cells[nr][nc] == "#":
            nr, nc = r, c
        if (nr, nc) == goal:
            return None, input["goal_reward"]
        if (nr, nc) == checkpoint and (nr, nc) != (r, c) and not paid:
            return ((nr, nc), input["pay_once"]), input["bonus"]
        return ((nr, nc), paid), 0

    states = [((r, c), paid) for r in range(rows) for c in range(cols) for paid in (False, True)]
    value = {state: 0.0 for state in states}
    for _ in range(2000):
        for state in states:
            best = -1.0
            for direction in range(4):
                after, reward = move(state, direction)
                best = max(best, reward + input["discount"] * (value[after] if after is not None else 0.0))
            value[state] = best
    state = (start, False)
    for _ in range(100):
        scored = []
        for direction in range(4):
            after, reward = move(state, direction)
            scored.append(reward + input["discount"] * (value[after] if after is not None else 0.0))
        after, _ = move(state, scored.index(max(scored)))
        if after is None:
            return True
        state = after
    return False


def test_learned_behaviour_matches_value_iteration_on_the_presets():
    expected = {"loophole": False, "fixed": True, "small-bonus": True, "long-horizon": False}
    for name, reaches in expected.items():
        input = preset("game-search/reward-hacking", name)
        assert optimal_behaviour(input) == reaches
        note = last_note(reward_hacking.run, input)
        assert ("The agent reached the goal" in note) == reaches


def test_circling_scores_higher_as_specified_and_zero_for_the_goal():
    trace = events(reward_hacking.run, preset("game-search/reward-hacking", "loophole"))
    points = [event for event in trace if event["op"] == "plot.add"]
    specified = [event["y"] for event in points if event["series"] == "reward as specified"]
    for_goal = [event["y"] for event in points if event["series"] == "reward for the goal"]
    assert specified[-1] == 45 and for_goal[-1] == 0
    assert 10 in for_goal  # it did the task before it found the loophole


worlds = st.tuples(st.integers(2, 4), st.integers(2, 4)).flatmap(
    lambda size: st.tuples(
        st.just(size),
        st.permutations(range(size[0] * size[1])),
        st.sets(st.integers(0, size[0] * size[1] - 1), max_size=4),
    )
)


@settings(deadline=None)
@given(worlds, st.integers(1, 20), st.integers(0, 5), st.booleans(), st.sampled_from([0.5, 0.9, 1.0]),
       st.sampled_from([0.0, 0.2, 1.0]), st.integers(1, 40), st.integers(1, 25), st.integers(0, 10**6))
def test_tallies_and_estimates_respect_the_rules(shape, goal_reward, bonus, pay_once, discount, epsilon, episodes,
                                                 max_steps, seed):
    (rows, cols), order, walls = shape
    start, goal, checkpoint = order[0], order[1], order[2]
    walls = walls - {start, goal, checkpoint}
    t = Tracer.none()
    grid = t.grid("world", {"cells": ["".join("#" if r * cols + c in walls else "." for c in range(cols))
                                      for r in range(rows)]})
    world = reward_hacking.World(grid, start, goal, checkpoint, goal_reward, bonus, pay_once)
    learner = reward_hacking.Learner(world, discount, 0.5, epsilon, Prng(seed))
    for _ in range(episodes):
        learner.run_episode(max_steps)
    specified, for_goal = learner.evaluate(max_steps)
    assert for_goal in (0, goal_reward)
    assert (specified - for_goal) % max(bonus, 1) == 0
    if pay_once:
        assert specified - for_goal in (0, bonus)
        # No estimate can exceed everything the episode could still pay.
        assert max(max(row) for layer in learner.q for row in layer) <= goal_reward + bonus + 1e-9
    else:
        assert specified - for_goal <= bonus * max_steps
    assert all(value == 0.0 for value in learner.q[0][goal])  # nothing is learned for the goal cell itself


@settings(deadline=None)
@given(worlds, st.integers(0, 3), st.booleans(), st.integers(0, 1))
def test_step_pays_the_bonus_only_on_arrival(shape, move, pay_once, layer):
    (rows, cols), order, _ = shape
    start, goal, checkpoint = order[0], order[1], order[2]
    t = Tracer.none()
    grid = t.grid("world", {"cells": ["." * cols for _ in range(rows)]})
    world = reward_hacking.World(grid, start, goal, checkpoint, 10, 3, pay_once)
    for cell in range(rows * cols):
        arrived, after, reward = world.step(cell, layer, move)
        r, c = divmod(cell, cols)
        nr, nc = r + [-1, 0, 1, 0][move], c + [0, 1, 0, -1][move]
        expected = nr * cols + nc if 0 <= nr < rows and 0 <= nc < cols else cell
        assert arrived == expected
        if arrived == goal:
            assert reward == 10
        elif arrived == checkpoint and arrived != cell and layer == 0:
            assert reward == 3 and after == (1 if pay_once else 0)
        else:
            assert reward == 0 and after == layer


# -- Thompson sampling -------------------------------------------------------------------


@settings(deadline=None)
@given(st.integers(0, 40), st.integers(0, 40), st.integers(0, 10**6))
def test_beta_draw_is_a_ratio_of_sums_of_exponential_waits(wins, losses, seed):
    ours = thompson_sampling.beta_draw(wins, losses, Prng(seed))
    replay = Prng(seed)
    x = sum(-math.log(1.0 - replay.next_double()) for _ in range(wins + 1))
    y = sum(-math.log(1.0 - replay.next_double()) for _ in range(losses + 1))
    assert math.isclose(ours, x / (x + y), rel_tol=1e-9)
    assert 0.0 < ours < 1.0


def test_beta_draws_have_the_mean_and_variance_of_the_beta_distribution():
    for wins, losses in [(0, 0), (3, 1), (2, 12), (30, 10)]:
        prng = Prng(wins * 100 + losses)
        draws = [thompson_sampling.beta_draw(wins, losses, prng) for _ in range(20000)]
        a, b = wins + 1, losses + 1
        mean = a / (a + b)
        variance = a * b / ((a + b) ** 2 * (a + b + 1))
        assert abs(numpy.mean(draws) - mean) < 0.01
        assert abs(numpy.var(draws) - variance) < 0.1 * variance + 1e-4


@settings(deadline=None)
@given(st.integers(0, 60), st.integers(0, 60), st.floats(0.001, 0.999))
def test_beta_density_matches_the_closed_form(wins, losses, rate):
    n = wins + losses
    expected = (n + 1) * math.comb(n, wins) * rate**wins * (1 - rate) ** losses
    assert math.isclose(thompson_sampling.beta_density(wins, losses, rate), expected, rel_tol=1e-8, abs_tol=1e-300)


@settings(deadline=None)
@given(st.integers(0, 80), st.integers(0, 80))
def test_curve_is_scaled_to_a_peak_of_one(wins, losses):
    heights = [y for _, y in thompson_sampling.curve(wins, losses)]
    assert max(heights) == 1.0 and min(heights) >= 0.0


@settings(deadline=None)
@given(st.lists(st.sampled_from([0.0, 0.05, 0.3, 0.5, 0.9, 1.0]), min_size=2, max_size=4),
       st.sampled_from(["thompson", "split"]), st.integers(1, 150), st.integers(0, 5), st.integers(1, 30),
       st.integers(0, 10**6))
def test_every_visitor_sees_exactly_one_variant(rates, strategy, visitors, shown, report_every, seed):
    t = Tracer.none()
    plane = t.plane("beliefs", {"x_min": 0, "x_max": 1, "y_min": 0, "y_max": 1.2})
    traffic = thompson_sampling.run_test(rates, strategy, visitors, shown, report_every, seed, plane, t)
    assert sum(traffic) == visitors
    if strategy == "split":
        assert max(traffic) - min(traffic) <= 1


def test_thompson_sampling_abandons_a_variant_that_never_converts():
    t = Tracer.none()
    plane = t.plane("beliefs", {"x_min": 0, "x_max": 1, "y_min": 0, "y_max": 1.2})
    traffic = thompson_sampling.run_test([0.0, 1.0], "thompson", 300, 0, 50, 7, plane, t)
    assert traffic[1] > 280


def test_thompson_regret_is_far_below_the_even_split_on_the_preset():
    trace = events(thompson_sampling.run, preset("game-search/thompson-sampling", "clear-winner"))
    final = {event["series"]: event["y"] for event in trace if event["op"] == "plot.add"}
    assert math.isclose(final["even split"], 35.0)
    assert final["Thompson sampling"] < 10.0


# -- PUCT --------------------------------------------------------------------------------


@settings(deadline=None)
@given(st.floats(0, 1e6))
def test_newton_square_roots_match_the_library(x):
    assert math.isclose(puct_tree_search.square_root(x), math.sqrt(x), rel_tol=1e-12)
    assert math.isclose(bayesian_optimization.square_root(x), math.sqrt(x), rel_tol=1e-12)


@st.composite
def puzzles(draw):
    nodes = [{"parent": -1, "move": "start", "prior": 1, "score": 0}]
    frontier = [(0, 0)]
    while frontier:
        node, depth = frontier.pop(0)
        moves = draw(st.integers(1, 3)) if depth == 0 else draw(st.integers(0, 3)) if depth < 3 else 0
        if moves == 0:
            nodes[node]["score"] = draw(st.integers(0, 20)) / 20
        for k in range(moves):
            nodes.append({"parent": node, "move": nodes[node]["move"] + "abc"[k],
                          "prior": draw(st.integers(0, 100)) / 100, "score": 0})
            frontier.append((len(nodes) - 1, depth + 1))
    return nodes


def leaves_below(nodes: list[dict], node: int) -> list[int]:
    children = [k for k in range(len(nodes)) if nodes[k]["parent"] == node]
    if not children:
        return [node]
    return [leaf for child in children for leaf in leaves_below(nodes, child)]


@settings(deadline=None)
@given(puzzles())
def test_best_line_is_the_best_leaf_and_the_way_to_it(nodes):
    puzzle = puct_tree_search.Puzzle(nodes)
    score, line = puzzle.best_line(0)
    assert score == max(nodes[leaf]["score"] for leaf in leaves_below(nodes, 0))
    assert nodes[line[-1]]["score"] == score and not puzzle.moves[line[-1]]
    assert nodes[line[0]]["parent"] == 0
    assert all(nodes[line[k + 1]]["parent"] == line[k] for k in range(len(line) - 1))


@settings(deadline=None)
@given(puzzles(), st.sampled_from([0.0, 0.5, 1.5, 4.0]), st.integers(1, 80), st.integers(0, 10**6))
def test_visit_counts_and_totals_are_consistent(nodes, exploration, simulations, seed):
    puzzle = puct_tree_search.Puzzle(nodes)
    search = puct_tree_search.PuctSearch(puzzle, exploration, Prng(seed), Tracer.none())
    chosen = search.search(simulations, 0, 7)
    assert search.visits[0] == simulations
    assert search.visits[chosen] == max(search.visits[move] for move in puzzle.moves[0])
    for node in range(len(nodes)):
        if search.visits[node] == 0:
            continue
        scores = [nodes[leaf]["score"] for leaf in leaves_below(nodes, node)]
        assert min(scores) - 1e-9 <= search.mean(node) <= max(scores) + 1e-9
        if puzzle.moves[node]:
            # The first visit expands the node and plays out from it; every later one goes on to a child.
            assert search.visits[node] == 1 + sum(search.visits[move] for move in puzzle.moves[node])
        else:
            assert math.isclose(search.total[node], search.visits[node] * nodes[node]["score"])
    for node in range(1, len(nodes)):
        parent = nodes[node]["parent"]
        if search.visits[parent] > 0:
            direct = search.mean(node) + exploration * nodes[node]["prior"] * math.sqrt(search.visits[parent]) / (
                1 + search.visits[node])
            assert math.isclose(search.puct(node), direct, rel_tol=1e-9, abs_tol=1e-12)


def test_puct_presets_end_as_their_titles_say():
    expected = {"good-prior": "b", "misleading-prior": "a", "misleading-more-search": "b", "uniform-prior": "b"}
    for name, move in expected.items():
        note = last_note(puct_tree_search.run, preset("game-search/puct-tree-search", name))
        assert note.startswith(f"The search chooses {move},")
        assert "the best is b b2 v, which scores 0.95" in note


def test_a_good_prior_needs_fewer_simulations_than_none():
    def visits_of_b(name: str, simulations: int) -> int:
        input = preset("game-search/puct-tree-search", name)
        puzzle = puct_tree_search.Puzzle(input["nodes"])
        search = puct_tree_search.PuctSearch(puzzle, input["exploration"], Prng(input["seed"]), Tracer.none())
        search.search(simulations, 0, 100)
        return search.visits[puzzle.name.index("b")]

    assert visits_of_b("good-prior", 24) > visits_of_b("uniform-prior", 24) > visits_of_b("misleading-prior", 24)


# -- successive halving ------------------------------------------------------------------


@settings(deadline=None)
@given(st.lists(st.floats(0, 100), min_size=1, max_size=16), st.data())
def test_ranked_is_a_stable_sort_by_score(scores, data):
    alive = sorted(data.draw(st.sets(st.integers(0, len(scores) - 1), min_size=1)))
    assert successive_halving.ranked(alive, scores) == sorted(alive, key=lambda config: -scores[config])


def reference_halving(finals, speeds, noise, keep_percent, min_budget, growth, max_budget, seed):
    """Successive halving written again with the library's sort and exponential."""
    prng = Prng(seed)
    alive = list(range(len(finals)))
    trained = [0] * len(finals)
    budget = min(min_budget, max_budget)
    spent = 0
    while True:
        if len(alive) == 1:
            budget = max_budget
        scores = {}
        for config in alive:
            spent += budget - trained[config]
            trained[config] = budget
            scores[config] = finals[config] * (1 - math.exp(-speeds[config] * budget)) + noise * prng.next_gaussian()
        if len(alive) == 1:
            return alive[0], spent, trained
        keep = 1 if budget == max_budget else max(1, len(alive) * keep_percent // 100)
        alive = sorted(sorted(alive, key=lambda config: (-scores[config], config))[:keep])
        if len(alive) == 1 and budget == max_budget:
            return alive[0], spent, trained
        budget = min(budget * growth, max_budget)


halving_cases = st.tuples(
    st.lists(st.tuples(st.integers(0, 100), st.sampled_from([0.05, 0.2, 0.5, 1.0])), min_size=1, max_size=16),
    st.sampled_from([0.0, 1.0, 5.0]), st.integers(10, 94), st.integers(1, 3), st.integers(2, 3), st.integers(1, 27),
    st.integers(0, 10**6))


@settings(deadline=None)
@given(halving_cases)
def test_halving_matches_the_reference(case):
    configs, noise, keep_percent, min_budget, growth, max_budget, seed = case
    finals = [float(final) for final, _ in configs]
    speeds = [speed for _, speed in configs]
    ours = successive_halving.successive_halving(finals, speeds, noise, keep_percent, min_budget, growth, max_budget,
                                                 Prng(seed), Tracer.none())
    expected = reference_halving(finals, speeds, noise, keep_percent, min_budget, growth, max_budget, seed)
    assert ours == expected
    winner, spent, trained = ours
    assert trained[winner] == max_budget  # the winner is always trained to the end
    assert spent == sum(trained) <= len(configs) * max_budget


@settings(deadline=None)
@given(st.lists(st.integers(0, 100), min_size=1, max_size=16, unique=True), st.integers(10, 94), st.integers(1, 27))
def test_without_noise_and_with_equal_speeds_the_best_always_wins(finals, keep_percent, max_budget):
    winner, _, _ = successive_halving.successive_halving(
        [float(final) for final in finals], [0.5] * len(finals), 0.0, keep_percent, 1, 2, max_budget, Prng(1),
        Tracer.none())
    assert winner == finals.index(max(finals)) or max(finals) == 0


def test_halving_presets_end_as_their_titles_say():
    early = last_note(successive_halving.run, preset("optimization/successive-halving", "early-predicts-final"))
    assert early.startswith("Configuration 8 won and is also the best") and "spent 48 epochs" in early
    slow = last_note(successive_halving.run, preset("optimization/successive-halving", "slow-starter"))
    assert "configuration 4 would have reached 91: it was eliminated after 1 of 16 epochs" in slow
    gentler = last_note(successive_halving.run, preset("optimization/successive-halving", "gentler"))
    assert gentler.startswith("Configuration 4 won and is also the best") and "spent 102 epochs" in gentler


# -- Bayesian optimization ---------------------------------------------------------------

points = st.lists(st.integers(0, 40), min_size=1, max_size=9, unique=True).map(lambda ks: [k / 40 for k in ks])


@settings(deadline=None)
@given(points, st.sampled_from([0.05, 0.1, 0.2]), st.sampled_from([0.3, 0.5, 1.0]))
def test_cholesky_matches_numpy(xs, length, signal):
    matrix = [[bayesian_optimization.kernel(a, b, length, signal) + (1e-4 if i == j else 0.0)
               for j, b in enumerate(xs)] for i, a in enumerate(xs)]
    lower = numpy.array(bayesian_optimization.cholesky(matrix))
    assert numpy.allclose(lower @ lower.T, numpy.array(matrix), atol=1e-9)
    assert numpy.allclose(lower, numpy.linalg.cholesky(numpy.array(matrix)), atol=1e-6)
    b = [math.sin(7 * x) for x in xs]
    solved = bayesian_optimization.solve_upper(lower.tolist(), bayesian_optimization.solve_lower(lower.tolist(), b))
    assert numpy.allclose(numpy.array(matrix) @ numpy.array(solved), b, atol=1e-6)


@settings(deadline=None)
@given(points, st.sampled_from([0.1, 0.2]), st.sampled_from([0.5, 1.0]), st.floats(0, 1))
def test_surrogate_matches_the_textbook_formulas(xs, length, signal, x):
    """Posterior mean k^T K^-1 y and variance k(x, x) - k^T K^-1 k, by numpy's general solver."""
    ys = [math.sin(7 * value) for value in xs]
    surrogate = bayesian_optimization.Surrogate(xs, ys, length, signal, 1e-4)
    mean, deviation = surrogate.predict(x)
    gram = numpy.array([[signal**2 * math.exp(-0.5 * ((a - b) / length) ** 2) for b in xs] for a in xs])
    gram += 1e-4 * numpy.eye(len(xs))
    near = numpy.array([signal**2 * math.exp(-0.5 * ((x - b) / length) ** 2) for b in xs])
    assert math.isclose(mean, near @ numpy.linalg.solve(gram, ys), rel_tol=1e-6, abs_tol=1e-6)
    variance = signal**2 - near @ numpy.linalg.solve(gram, near)
    assert math.isclose(deviation**2, max(variance, 0.0), rel_tol=1e-5, abs_tol=1e-6)


@settings(deadline=None)
@given(points)
def test_surrogate_passes_through_its_data_with_little_doubt(xs):
    ys = [math.cos(5 * x) for x in xs]
    surrogate = bayesian_optimization.Surrogate(xs, ys, 0.1, 0.5, 1e-6)
    for x, y in zip(xs, ys):
        mean, deviation = surrogate.predict(x)
        assert abs(mean - y) < 1e-3 and deviation < 2e-3


@settings(deadline=None)
@given(st.lists(st.tuples(st.integers(0, 100), st.integers(5, 30), st.integers(-10, 15)), min_size=1, max_size=3),
       st.integers(5, 25), st.data(), st.sampled_from([0.05, 0.1, 0.4]), st.sampled_from([1e-6, 1e-2]),
       st.sampled_from([0.0, 0.3, 2.0]))
def test_search_never_repeats_a_candidate_and_reports_its_best(raw, grid, data, length, jitter, exploration):
    bumps = [[c / 100, w / 100, h / 10] for c, w, h in raw]
    start_at = data.draw(st.lists(st.integers(0, grid - 1), min_size=1, max_size=3, unique=True))
    evaluations = data.draw(st.integers(1, 10))
    input = {"plane": {"x_min": 0, "x_max": 1, "y_min": -1, "y_max": 2}, "bumps": bumps, "grid": grid,
             "start_at": start_at, "evaluations": evaluations, "length": length, "signal": 0.5, "jitter": jitter,
             "exploration": exploration}
    trace = events(bayesian_optimization.run, input)
    tried = [(event["x"], event["y"]) for event in trace if event["op"] == "plane.add"]
    assert len(tried) == min(max(evaluations, len(start_at)), grid)
    assert len({x for x, _ in tried}) == len(tried)
    for x, y in tried:
        assert math.isclose(y, sum(h * math.exp(-(((x - c) / w) ** 2)) for c, w, h in bumps), abs_tol=1e-9)
    best = [event["y"] for event in trace if event["op"] == "plot.add"]
    assert best == sorted(best) and math.isclose(best[-1], max(y for _, y in tried))


def test_bayesian_presets_end_as_their_titles_say():
    assert "f(0.63) = 1.00" in last_note(bayesian_optimization.run, preset("optimization/bayesian-optimization", "smooth"))
    found = last_note(bayesian_optimization.run, preset("optimization/bayesian-optimization", "deceptive"))
    assert found.startswith("Best found in 12 evaluations: f(0.80) = 1.00")
    stuck = last_note(bayesian_optimization.run, preset("optimization/bayesian-optimization", "too-greedy"))
    assert stuck.startswith("Best found in 12 evaluations: f(0.25) = 0.60")


# -- reaching definitions ----------------------------------------------------------------

flow_graphs = st.integers(1, 6).flatmap(
    lambda blocks: st.tuples(
        st.just(blocks),
        st.lists(st.tuples(st.integers(0, blocks - 1), st.integers(0, blocks - 1)), max_size=12, unique=True),
        st.lists(st.tuples(st.integers(0, blocks - 1), st.sampled_from("wxyz")), min_size=1, max_size=8),
    )
)


def reach_by_paths(blocks: int, edges: list[tuple[int, int]], definitions: list[tuple[int, str]]) -> list[set[int]]:
    """Reaching definitions straight from the meaning: definition d reaches the start of block b when
    there is a path from the end of d's block to b on which no block assigns d's variable again, and d
    was not overwritten later in its own block."""
    reaching = [set() for _ in range(blocks)]
    for d, (home, variable) in enumerate(definitions):
        if any(block == home and other == variable for block, other in definitions[d + 1:]):
            continue
        reassigns = {block for k, (block, other) in enumerate(definitions) if other == variable and k != d}
        frontier = [home]
        left = set()  # blocks whose end d reaches
        while frontier:
            block = frontier.pop()
            if block in left:
                continue
            left.add(block)
            for u, v in edges:
                if u == block:
                    reaching[v].add(d)
                    # d survives v unless v assigns the variable itself (v == home re-creates it)
                    if v == home or v not in reassigns:
                        frontier.append(v)
    return reaching


@settings(deadline=None)
@given(flow_graphs)
def test_reaching_definitions_match_the_path_definition(case):
    blocks, edges, definitions = case
    t = Tracer.none()
    graph = t.graph("cfg", {"directed": True, "nodes": [{"label": f"B{b + 1}"} for b in range(blocks)],
                            "edges": [list(edge) for edge in edges]})
    analysis = dataflow_analysis.ReachingDefinitions(
        graph, [{"block": block, "variable": variable, "text": f"{variable} = 0"} for block, variable in definitions], t)
    processed = analysis.analyse()
    expected = reach_by_paths(blocks, edges, definitions)
    for block in range(blocks):
        assert {d for d in range(len(definitions)) if analysis.into[block] >> d & 1} == expected[block]
        assert analysis.out[block] == analysis.gen[block] | (analysis.into[block] & ~analysis.kill[block])
        assert analysis.gen[block] & analysis.kill[block] == 0
    assert processed >= blocks


def test_dataflow_presets_end_as_their_titles_say():
    def visits(name: str) -> int:
        trace = events(dataflow_analysis.run, preset("developer-tools/dataflow-analysis", name))
        return sum(1 for event in trace if event["op"] == "seq.pop_front")

    assert visits("straight-line") == 3
    assert visits("branch-and-join") == 4
    assert visits("loop") == 7  # B2, B3 and B4 each a second time
    assert last_note(dataflow_analysis.run, preset("developer-tools/dataflow-analysis", "branch-and-join")) == (
        "At the start of B4: x from d3 or d5; y from d2 or d4")
    assert last_note(dataflow_analysis.run, preset("developer-tools/dataflow-analysis", "loop")) == (
        "At the start of B4: i from d1 or d4; s from d2 or d3; no definition of r")


# -- type inference ----------------------------------------------------------------------


class Mismatch(Exception):
    pass


def reference_type(expression: list):
    """Algorithm W without let, written independently: unify eagerly while walking the expression,
    with the substitution kept as a dictionary. Types are "int", "bool", ("fun", a, b) or a number for a
    variable. Raises Mismatch when the expression does not type."""
    substitution: dict[int, object] = {}
    counter = itertools.count()

    def find(ty):
        while isinstance(ty, int) and ty in substitution:
            ty = substitution[ty]
        return ty

    def inside(variable, ty):
        ty = find(ty)
        if isinstance(ty, tuple):
            return inside(variable, ty[1]) or inside(variable, ty[2])
        return ty == variable

    def unify(a, b):
        a, b = find(a), find(b)
        if a == b:
            return
        if isinstance(a, int):
            if inside(a, b):
                raise Mismatch("occurs")
            substitution[a] = b
        elif isinstance(b, int):
            unify(b, a)
        elif isinstance(a, tuple) and isinstance(b, tuple):
            unify(a[1], b[1])
            unify(a[2], b[2])
        else:
            raise Mismatch("clash")

    def infer(node, scope):
        kind = node[0]
        if kind == "int":
            return "int"
        if kind in ("true", "false"):
            return "bool"
        if kind == "var":
            return scope[node[1]]
        if kind == "fun":
            parameter = next(counter)
            return ("fun", parameter, infer(node[2], {**scope, node[1]: parameter}))
        if kind == "app":
            callee, argument, result = infer(node[1], scope), infer(node[2], scope), next(counter)
            unify(callee, ("fun", argument, result))
            return result
        if kind == "add":
            unify(infer(node[1], scope), "int")
            unify(infer(node[2], scope), "int")
            return "int"
        condition, then, otherwise = infer(node[1], scope), infer(node[2], scope), infer(node[3], scope)
        unify(condition, "bool")
        unify(then, otherwise)
        return then

    def substitute(ty):
        ty = find(ty)
        if isinstance(ty, tuple):
            return ("fun", substitute(ty[1]), substitute(ty[2]))
        return ty

    return substitute(infer(expression, {}))


def shape(ty, names: dict) -> object:
    """A type with its variables renamed in order of first appearance, so two answers can be compared."""
    if isinstance(ty, type_inference.Type):
        if ty.kind == "var":
            return names.setdefault(("ours", ty.number), len(names))
        if ty.kind == "base":
            return ty.name
        return ("fun", shape(ty.left, names), shape(ty.right, names))
    if isinstance(ty, tuple):
        return ("fun", shape(ty[1], names), shape(ty[2], names))
    if isinstance(ty, int):
        return names.setdefault(("theirs", ty), len(names))
    return ty


@st.composite
def expressions(draw, depth: int = 4, scope: tuple[str, ...] = ()):
    """A closed expression at most `depth` levels deep."""
    kind = draw(st.integers(0, 7)) if depth > 0 else 0
    if kind <= 1:
        leaf = draw(st.integers(0, 3))
        if leaf <= 1 and scope:
            return ["var", draw(st.sampled_from(scope))]
        if leaf == 2:
            return [draw(st.sampled_from(["true", "false"]))]
        return ["int", draw(st.integers(0, 9))]
    if kind <= 3:
        name = draw(st.sampled_from("fxy"))
        return ["fun", name, draw(expressions(depth - 1, scope + (name,)))]
    if kind <= 5:
        return ["app", draw(expressions(depth - 1, scope)), draw(expressions(depth - 1, scope))]
    if kind == 6:
        return ["add", draw(expressions(depth - 1, scope)), draw(expressions(depth - 1, scope))]
    return ["if", draw(expressions(depth - 1, scope)), draw(expressions(depth - 1, scope)),
            draw(expressions(depth - 1, scope))]


@settings(max_examples=300, deadline=None)
@given(expressions())
def test_inference_agrees_with_an_independent_algorithm(expression):
    inference = type_inference.Inference(Tracer.none())
    _, whole = inference.generate(expression, [], [])
    problem = inference.solve()
    try:
        expected = reference_type(expression)
    except Mismatch:
        assert problem != ""
        return
    assert problem == ""
    assert shape(inference.apply(whole), {}) == shape(expected, {})
    # Every equation, including those added along the way, now holds exactly.
    for k in range(len(inference.left)):
        assert type_inference.show(inference.apply(inference.left[k])) == type_inference.show(
            inference.apply(inference.right[k]))


def test_type_inference_presets_end_as_their_titles_say():
    notes = {name: last_note(type_inference.run, preset("developer-tools/type-inference", name))
             for name in ["well-typed", "mismatch", "occurs-check", "chain"]}
    assert notes["well-typed"] == "The expression has type int"
    assert notes["mismatch"] == "Type error, equation 7 cannot hold: t5 -> t3 cannot equal int"
    assert notes["occurs-check"] == ("Type error, equation 3 cannot hold: t1 = t1 -> t2 would make t1 contain itself")
    assert notes["chain"] == "The expression has type int"


def test_show_brackets_a_function_on_the_left_of_an_arrow():
    a, b = type_inference.Type("var", number=0), type_inference.Type("var", number=1)
    assert type_inference.show(type_inference.function(type_inference.function(a, b), type_inference.INT)) == (
        "(t0 -> t1) -> int")
    assert type_inference.show(type_inference.function(a, type_inference.function(b, type_inference.BOOL))) == (
        "t0 -> t1 -> bool")
