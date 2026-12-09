"""Expectimax, negamax, beam search, policy iteration, SARSA, bandits, DPLL, chaining and the eight
puzzle, each checked against a brute-force answer or a plainly written reference."""

import math
from collections import deque
from fractions import Fraction
from itertools import pairwise, product

from hypothesis import given, settings
from hypothesis import strategies as st

from algoviz import Prng, Tracer
from topics.game_search import (
    beam_search,
    dpll_sat_solver,
    eight_puzzle,
    expectimax,
    forward_chaining,
    multi_armed_bandit,
    negamax,
    policy_iteration,
    sarsa,
)

# -- expectimax ------------------------------------------------------------------------


@st.composite
def chance_trees(draw):
    """Max at the root, then up to two levels of chance, min or max, with one to three branches each."""
    levels = ["max"] + draw(st.lists(st.sampled_from(["chance", "min", "max"]), max_size=2))
    scores = st.integers(-20, 20)

    def level(depth: int):
        if depth == len(levels):
            return scores
        return st.lists(level(depth + 1), min_size=1, max_size=3)

    return levels, draw(level(0))


def exact_value(tree, levels: list[str], depth: int = 0, chance_is_min: bool = False) -> Fraction:
    """The definition, with exact fractions."""
    if depth == len(levels):
        return Fraction(tree)
    values = [exact_value(subtree, levels, depth + 1, chance_is_min) for subtree in tree]
    kind = levels[depth]
    if kind == "max":
        return max(values)
    if kind == "min" or chance_is_min:
        return min(values)
    return sum(values, Fraction(0)) / len(values)


@given(chance_trees())
def test_expectimax_matches_the_definition_and_minimax_takes_the_worst_roll(case):
    levels, tree = case
    value, move, sure, cautious = expectimax.solve(tree, levels, Tracer.none())
    root_values = [exact_value(subtree, levels, 1) for subtree in tree]
    root_worst = [exact_value(subtree, levels, 1, chance_is_min=True) for subtree in tree]
    assert math.isclose(value, float(max(root_values)), abs_tol=1e-9)
    assert math.isclose(sure, float(max(root_worst)), abs_tol=1e-9)
    assert root_worst[cautious] == max(root_worst) and root_worst.index(max(root_worst)) == cautious
    assert math.isclose(float(root_values[move]), value, abs_tol=1e-9)
    # Minimax can only be more pessimistic than expectimax.
    assert sure <= value + 1e-9


def test_expectimax_shows_values_to_two_decimals():
    assert [expectimax.shown(v) for v in (6.0, 5.5, 13 / 3, -2.25, -0.004, 0.125)] == ["6", "5.5", "4.33", "-2.25", "0", "0.13"]


# -- negamax ---------------------------------------------------------------------------


@st.composite
def scored_trees(draw, depth: int):
    """A position with an estimate and up to three moves; games may end early, but not at the root."""

    def position(remaining: int, root: bool):
        score = draw(st.integers(-5, 5))
        if remaining == 0 or (not root and draw(st.booleans()) and draw(st.booleans())):
            return {"score": score, "moves": []}
        count = draw(st.integers(1, 3))
        return {"score": score, "moves": [position(remaining - 1, False) for _ in range(count)]}

    return position(depth, True)


def cut_off_minimax(tree: dict, depth: int, maximizing: bool = True) -> int:
    """Minimax from Max's point of view, using the estimate where the look-ahead stops."""
    if not tree["moves"] or depth == 0:
        return tree["score"]
    values = [cut_off_minimax(move, depth - 1, not maximizing) for move in tree["moves"]]
    return max(values) if maximizing else min(values)


def size(tree: dict) -> int:
    return 1 + sum(size(move) for move in tree["moves"])


@given(st.integers(1, 4).flatmap(lambda depth: st.tuples(st.just(depth), scored_trees(depth))))
def test_negamax_finds_the_minimax_value_of_the_deepest_pass(case):
    depth, tree = case
    value, line, cost, plain = negamax.solve(tree, depth, Tracer.none())
    assert value == cut_off_minimax(tree, depth)
    # The first move of the line achieves the value.
    assert cut_off_minimax(tree["moves"][line[0]], depth - 1, False) == value
    assert 1 <= cost <= size(tree) and 1 <= plain <= size(tree)


# -- beam search -----------------------------------------------------------------------


@st.composite
def beam_problems(draw):
    count = draw(st.integers(1, 9))
    pairs = [(u, v) for u in range(count) for v in range(count) if u != v]
    edges = draw(st.lists(st.sampled_from(pairs), unique_by=lambda e: (min(e), max(e)), max_size=16)) if pairs else []
    nodes = [{"label": chr(ord("A") + i), "x": 0.5, "y": 0.5} for i in range(count)]
    guess = draw(st.lists(st.integers(0, 6), min_size=count, max_size=count))
    start, goal = draw(st.integers(0, count - 1)), draw(st.integers(0, count - 1))
    return {"directed": False, "nodes": nodes, "edges": [list(e) for e in edges]}, guess, start, goal, draw(st.integers(1, 3))


def reference_beam(graph: dict, guess: list[int], start: int, goal: int, width: int) -> list[int]:
    """Level by level: the unseen neighbours of the beam, sorted by (estimate, node), cut to the width."""
    n = len(graph["nodes"])
    adjacent = [[] for _ in range(n)]
    for u, v in graph["edges"]:
        adjacent[u].append(v)
        adjacent[v].append(u)
    parent = {start: None}
    beam = [start]
    while beam and goal not in parent:
        found = []
        for u in beam:
            for v in adjacent[u]:
                if v not in parent:
                    parent[v] = u
                    found.append(v)
        beam = sorted(found, key=lambda v: (guess[v], v))[:width]
        if goal in found and goal not in beam:
            return []
    if goal not in parent:
        return []
    path = [goal]
    while path[-1] != start:
        path.append(parent[path[-1]])
    return path[::-1]


@given(beam_problems())
def test_beam_search_matches_a_plain_level_by_level_version(problem):
    spec, guess, start, goal, width = problem
    t = Tracer.none()
    path = beam_search.beam_search(t.graph("map", spec), guess, start, goal, width, t)
    assert path == reference_beam(spec, guess, start, goal, width)


# -- policy iteration ------------------------------------------------------------------


@st.composite
def worlds(draw):
    rows, cols = draw(st.integers(1, 4)), draw(st.integers(3, 5))
    cells = [[draw(st.sampled_from("...#")) for _ in range(cols)] for _ in range(rows)]
    start, goal, pit = draw(st.lists(st.integers(0, rows * cols - 1), min_size=3, max_size=3, unique=True))
    for place in (start, goal, pit):
        cells[place // cols][place % cols] = "."
    return ["".join(row) for row in cells], start, goal, pit


@settings(deadline=None)
@given(worlds(), st.sampled_from([0.0, -0.04, -0.5]), st.sampled_from([0.5, 0.9]), st.integers(0, 3))
def test_policy_iteration_ends_with_values_no_single_change_can_improve(layout, step_reward, discount, first):
    cells, _, goal_cell, pit_cell = layout
    cols = len(cells[0])
    t = Tracer.none()
    world = policy_iteration.GridWorld(cells)
    goal = world.state[goal_cell // cols][goal_cell % cols]
    pit = world.state[pit_cell // cols][pit_cell % cols]
    graph = t.graph("world", world.drawing(goal, pit))
    solver = policy_iteration.PolicyIteration(world, graph, goal, pit, step_reward, discount, t)
    solver.solve(first, 1e-12, 2000)
    # The optimal values by value iteration, from scratch, and the Bellman optimality condition.
    optimal = [0.0] * graph.size()
    optimal[goal], optimal[pit] = 1.0, -1.0
    for _ in range(2000):
        for s in range(graph.size()):
            targets = [v for u, v, _ in graph.edges() if u == s]
            if s not in (goal, pit) and targets:
                optimal[s] = max(step_reward + discount * optimal[v] for v in targets)
    for s in range(graph.size()):
        if solver.policy[s] != -1:
            assert math.isclose(solver.values[s], optimal[s], abs_tol=1e-6)


# -- SARSA -----------------------------------------------------------------------------


def reference_sarsa(rows, cols, cliff, discount, rate, epsilon, episodes, max_steps, seed):
    """SARSA written out plainly, drawing random numbers in the same order."""
    prng = Prng(seed)
    start, goal = (rows - 1) * cols, rows * cols - 1
    q = [[0.0] * 4 for _ in range(rows * cols)]

    def greedy(cell):
        return max(range(4), key=lambda m: (q[cell][m], -m))

    def choose(cell):
        if prng.next_double() < epsilon:
            return prng.next_int(4)
        return greedy(cell)

    for _ in range(episodes):
        cell, move, steps = start, None, 0
        move = choose(cell)
        while cell != goal and steps < max_steps:
            r, c = divmod(cell, cols)
            r, c = r + [-1, 0, 1, 0][move], c + [0, 1, 0, -1][move]
            arrived = r * cols + c if 0 <= r < rows and 0 <= c < cols else cell
            reward = -1.0
            if arrived in cliff:
                reward, arrived = -100.0, start
            steps += 1
            following, ahead = 0, 0.0
            if arrived != goal:
                following = choose(arrived)
                ahead = q[arrived][following]
            q[cell][move] += rate * (reward + discount * ahead - q[cell][move])
            cell, move = arrived, following
    return q


@settings(deadline=None)
@given(
    st.integers(2, 4),
    st.integers(3, 6),
    st.sampled_from([0.9, 1.0]),
    st.sampled_from([0.1, 0.5, 1.0]),
    st.sampled_from([0.0, 0.1, 0.5]),
    st.integers(1, 20),
    st.integers(0, 999),
)
def test_sarsa_learns_the_same_estimates_as_a_plain_version(rows, cols, discount, rate, epsilon, episodes, seed):
    t = Tracer.none()
    world = t.grid("world", {"cells": ["." * cols] * rows})
    cliff_cells = {(rows - 1) * cols + c for c in range(1, cols - 1)}
    cliff = [cell in cliff_cells for cell in range(rows * cols)]
    agent = sarsa.Sarsa(world, (rows - 1) * cols, rows * cols - 1, cliff, discount, rate, epsilon, Prng(seed), t)
    agent.learn(episodes, 200, 5)
    assert agent.q == reference_sarsa(rows, cols, cliff_cells, discount, rate, epsilon, episodes, 200, seed)
    # Every reward is negative and the estimates start at 0, so no estimate ever rises above 0.
    assert all(value <= 0.0 for row in agent.q for value in row)


# -- bandits ---------------------------------------------------------------------------


def reference_bandit(rates, strategy, epsilon, pulls, seed):
    prng = Prng(seed)
    counts, wins = [0] * len(rates), [0] * len(rates)
    for n in range(pulls):
        untried = [arm for arm in range(len(rates)) if counts[arm] == 0]
        if strategy == "ucb1":
            if untried:
                arm = untried[0]
            else:
                scores = [wins[a] / counts[a] + math.sqrt(2 * math.log(n) / counts[a]) for a in range(len(rates))]
                arm = scores.index(max(scores))
        elif prng.next_double() < epsilon:
            arm = prng.next_int(len(rates))
        else:
            estimates = [wins[a] / counts[a] if counts[a] else 0.0 for a in range(len(rates))]
            arm = estimates.index(max(estimates))
        counts[arm] += 1
        wins[arm] += prng.next_double() < rates[arm]
    return counts


@given(
    st.lists(st.integers(0, 100).map(lambda p: p / 100), min_size=2, max_size=5),
    st.sampled_from(["epsilon-greedy", "ucb1"]),
    st.sampled_from([0.0, 0.1, 0.5]),
    st.integers(1, 120),
    st.integers(0, 999),
)
def test_bandit_pulls_match_a_plain_version(rates, strategy, epsilon, pulls, seed):
    counts = multi_armed_bandit.play(rates, strategy, epsilon, pulls, 5, seed, Tracer.none())
    assert sum(counts) == pulls
    assert counts == reference_bandit(rates, strategy, epsilon, pulls, seed)
    if strategy == "ucb1" and pulls >= len(rates):
        assert min(counts) >= 1


def test_square_root_agrees_with_the_library():
    for value in [0.0, 1e-6, 0.5, 2.0, 10.0, 1234.5]:
        assert math.isclose(multi_armed_bandit.square_root(value), math.sqrt(value), rel_tol=1e-15, abs_tol=1e-300)


# -- DPLL ------------------------------------------------------------------------------


@st.composite
def formulas(draw):
    variables = draw(st.integers(1, 5))
    clause = st.lists(st.integers(1, variables), min_size=1, max_size=3, unique=True).flatmap(
        lambda vs: st.tuples(*[st.sampled_from([v, -v]) for v in vs]).map(list)
    )
    return variables, draw(st.lists(clause, min_size=1, max_size=9))


@given(formulas())
def test_dpll_agrees_with_trying_every_assignment(case):
    variables, clauses = case
    found = dpll_sat_solver.satisfiable(variables, clauses, Tracer.none())
    possible = any(
        all(any((literal > 0) == values[abs(literal) - 1] for literal in clause) for clause in clauses)
        for values in product([False, True], repeat=variables)
    )
    assert (found is not None) == possible
    if found is not None:
        # Every clause has a literal made true; undecided variables (0) can be either.
        assert all(any(found[abs(literal) - 1] == (1 if literal > 0 else -1) for literal in clause) for clause in clauses)


# -- forward and backward chaining -----------------------------------------------------


@st.composite
def knowledge_bases(draw):
    count = draw(st.integers(2, 7))
    names = [chr(ord("A") + i) for i in range(count)]
    rule = st.lists(st.sampled_from(names), min_size=2, max_size=4, unique=True).map(
        lambda chosen: {"if": chosen[:-1], "then": chosen[-1], "x": 0.5, "y": 0.5}
    )
    return {
        "symbols": [{"label": name, "x": 0.5, "y": 0.5} for name in names],
        "rules": draw(st.lists(rule, min_size=1, max_size=8)),
        "facts": draw(st.lists(st.sampled_from(names), unique=True)),
        "goal": draw(st.sampled_from(names)),
    }


def closure(kb: dict) -> set[str]:
    """Everything that follows: apply every rule until nothing changes."""
    known = set(kb["facts"])
    changed = True
    while changed:
        changed = False
        for rule in kb["rules"]:
            if rule["then"] not in known and all(p in known for p in rule["if"]):
                known.add(rule["then"])
                changed = True
    return known


@given(knowledge_bases(), st.sampled_from(["forward", "backward"]))
def test_chaining_proves_exactly_what_follows(kb, method):
    assert forward_chaining.solve({**kb, "method": method}, Tracer.none()) == (kb["goal"] in closure(kb))


# -- eight puzzle ----------------------------------------------------------------------


def neighbours(tiles: tuple[int, ...]):
    blank = tiles.index(0)
    r, c = divmod(blank, 3)
    for dr, dc in ((-1, 0), (0, 1), (1, 0), (0, -1)):
        if 0 <= r + dr < 3 and 0 <= c + dc < 3:
            other = (r + dr) * 3 + c + dc
            moved = list(tiles)
            moved[blank], moved[other] = moved[other], 0
            yield tuple(moved)


def fewest_moves(tiles: tuple[int, ...]) -> int:
    """Breadth-first search from the board."""
    goal = tuple(eight_puzzle.GOAL)
    seen = {tiles: 0}
    queue = deque([tiles])
    while queue:
        board = queue.popleft()
        if board == goal:
            return seen[board]
        for nxt in neighbours(board):
            if nxt not in seen:
                seen[nxt] = seen[board] + 1
                queue.append(nxt)
    raise AssertionError("unreachable")


@st.composite
def scrambles(draw):
    tiles = tuple(eight_puzzle.GOAL)
    for _ in range(draw(st.integers(0, 12))):
        tiles = draw(st.sampled_from(list(neighbours(tiles))))
    return tiles


@settings(deadline=None)
@given(scrambles(), st.sampled_from(["manhattan", "misplaced"]))
def test_eight_puzzle_finds_a_shortest_solution(tiles, heuristic):
    t = Tracer.none()
    board = t.grid("board", {"values": [[tile or None for tile in tiles[r * 3 : r * 3 + 3]] for r in range(3)]})
    assert eight_puzzle.solvable(list(tiles))
    path = eight_puzzle.EightPuzzle(board, heuristic, t).search(list(tiles))
    assert path[0] == eight_puzzle.encode(list(tiles)) and path[-1] == eight_puzzle.encode(eight_puzzle.GOAL)
    assert len(path) - 1 == fewest_moves(tiles)
    for before, after in pairwise(path):
        assert tuple(eight_puzzle.decode(after)) in set(neighbours(tuple(eight_puzzle.decode(before))))


@given(scrambles())
def test_swapping_two_tiles_makes_the_puzzle_unsolvable(tiles):
    tiles = list(tiles)
    a, b = [i for i in range(9) if tiles[i] != 0][:2]
    tiles[a], tiles[b] = tiles[b], tiles[a]
    assert not eight_puzzle.solvable(tiles)
    # Both heuristics are admissible: never more than the true number of moves.
    swapped_back = list(tiles)
    swapped_back[a], swapped_back[b] = swapped_back[b], swapped_back[a]
    moves = fewest_moves(tuple(swapped_back))
    assert eight_puzzle.manhattan(swapped_back) <= moves and eight_puzzle.misplaced(swapped_back) <= moves
