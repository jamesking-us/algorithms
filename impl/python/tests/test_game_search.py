"""Game and planning search topics checked against independent reference implementations."""

import math
from functools import cache
from itertools import pairwise, product

from hypothesis import given
from hypothesis import strategies as st

from algoviz import Prng, Tracer
from topics.game_search import (
    alpha_beta_pruning,
    constraint_satisfaction,
    minimax,
    q_learning,
    value_iteration,
)
from topics.game_search import monte_carlo_tree_search as tree_search

# -- game trees ------------------------------------------------------------------------


@st.composite
def game_trees(draw, max_depth: int = 4):
    """A depth and nested lists that deep, with one to three moves at every position."""
    depth = draw(st.integers(1, max_depth))
    scores = st.integers(-3, 3) if draw(st.booleans()) else st.integers(-50, 50)

    def level(remaining: int):
        if remaining == 0:
            return scores
        return st.lists(level(remaining - 1), min_size=1, max_size=3)

    return depth, draw(level(depth))


def game_value(tree, depth: int, maximizing: bool = True) -> int:
    """The definition, straight from the nested lists."""
    if depth == 0:
        return tree
    replies = [game_value(subtree, depth - 1, not maximizing) for subtree in tree]
    return max(replies) if maximizing else min(replies)


def follow(tree, line: list[int]):
    """Where a sequence of moves leads."""
    for move in line:
        tree = tree[move]
    return tree


def count_leaves(tree, depth: int) -> int:
    return 1 if depth == 0 else sum(count_leaves(subtree, depth - 1) for subtree in tree)


@given(game_trees())
def test_minimax_matches_the_definition(case):
    depth, tree = case
    value, line = minimax.solve(tree, depth, Tracer.none())
    assert value == game_value(tree, depth)
    # The line of play runs to a leaf, every position on it has the root's value, and each
    # move is the first one that achieves it.
    assert len(line) == depth
    position = tree
    for ply, move in enumerate(line):
        maximizing = ply % 2 == 0
        replies = [game_value(subtree, depth - ply - 1, not maximizing) for subtree in position]
        assert move == replies.index(value)
        position = position[move]
    assert follow(tree, line) == value


@given(game_trees())
def test_alpha_beta_agrees_with_minimax_and_never_looks_at_more(case):
    depth, tree = case
    value, line, leaves = alpha_beta_pruning.solve(tree, depth, Tracer.none())
    expected_value, expected_line = minimax.solve(tree, depth, Tracer.none())
    assert value == expected_value == game_value(tree, depth)
    assert line == expected_line
    assert 1 <= leaves <= count_leaves(tree, depth)


def test_alpha_beta_prunes_most_with_the_best_move_first():
    """A uniform tree of depth 4 and branching 2: 7 leaves at best, all 16 at worst."""
    best = [[[[5, 6], [1, 3]], [[7, 8], [2, 6]]], [[[2, 4], [1, 9]], [[7, 8], [3, 9]]]]
    worst = [[[[9, 3], [8, 7]], [[9, 1], [4, 2]]], [[[6, 2], [8, 7]], [[3, 1], [6, 5]]]]
    assert alpha_beta_pruning.solve(best, 4, Tracer.none())[2] == 7
    assert alpha_beta_pruning.solve(worst, 4, Tracer.none())[2] == 16


# -- map colouring ---------------------------------------------------------------------


@st.composite
def maps(draw):
    """A random map in the standard graph shape: regions and the borders between them."""
    regions = draw(st.integers(1, 7))
    pairs = [(u, v) for u in range(regions) for v in range(u + 1, regions)]
    borders = draw(st.lists(st.sampled_from(pairs), unique=True, max_size=14)) if pairs else []
    nodes = [{"label": f"R{region}"} for region in range(regions)]
    return {"directed": False, "nodes": nodes, "edges": [list(border) for border in borders]}


def colourable(regions: int, borders: list[list[int]], colours: int) -> bool:
    """Try every assignment of colours to regions."""
    return any(
        all(choice[u] != choice[v] for u, v in borders) for choice in product(range(colours), repeat=regions)
    )


@given(maps(), st.integers(1, 4), st.booleans(), st.booleans())
def test_map_colouring_finds_a_colouring_exactly_when_one_exists(borders, colours, mrv, ac3):
    t = Tracer.none()
    problem = constraint_satisfaction.MapColouring(t.graph("map", borders), colours, mrv, ac3, t)
    found = problem.solve()
    regions = len(borders["nodes"])
    if colourable(regions, borders["edges"], colours):
        assert len(found) == regions
        assert all(0 <= colour < colours for colour in found)
        assert all(found[u] != found[v] for u, v in borders["edges"])
    else:
        assert found == []
    # Whatever happened, every choice that was undone gave back the colours it had ruled out.
    if not found:
        assert all(all(row) for row in problem.allowed)


def australia(order: list[str]) -> dict:
    borders = ["WA-NT", "WA-SA", "NT-SA", "NT-Q", "SA-Q", "SA-NSW", "SA-V", "Q-NSW", "NSW-V"]
    edges = [[order.index(a), order.index(b)] for a, b in (border.split("-") for border in borders)]
    return {"directed": False, "nodes": [{"label": name} for name in order], "edges": edges}


def test_map_colouring_order_and_inference_decide_how_much_is_undone():
    """The same map, in an order that walks into dead ends, with and without the two remedies."""
    unlucky = ["WA", "NT", "NSW", "T", "V", "SA", "Q"]
    undone = {}
    for name, mrv, ac3 in [("plain", False, False), ("mrv", True, False), ("ac3", False, True)]:
        t = Tracer.none()
        problem = constraint_satisfaction.MapColouring(t.graph("map", australia(unlucky)), 3, mrv, ac3, t)
        assert len(problem.solve()) == 7
        undone[name] = problem.backtracks
    assert undone == {"plain": 13, "mrv": 0, "ac3": 0}


# -- grid worlds -----------------------------------------------------------------------


@st.composite
def grid_worlds(draw):
    """Rows of open cells and walls, with a start, a goal and a pit on three different open cells."""
    rows, cols = draw(st.integers(1, 5)), draw(st.integers(3, 6))
    cells = [[draw(st.sampled_from("...#")) for _ in range(cols)] for _ in range(rows)]
    start, goal, pit = draw(st.lists(st.integers(0, rows * cols - 1), min_size=3, max_size=3, unique=True))
    for place in (start, goal, pit):
        cells[place // cols][place % cols] = "."
    return ["".join(row) for row in cells], start, goal, pit


def open_neighbours(cells: list[str], cell: int) -> list[int]:
    rows, cols = len(cells), len(cells[0])
    r, c = cell // cols, cell % cols
    around = [(r - 1, c), (r, c + 1), (r + 1, c), (r, c - 1)]
    return [nr * cols + nc for nr, nc in around if 0 <= nr < rows and 0 <= nc < cols and cells[nr][nc] == "."]


def steps_to(cells: list[str], exit: int, other_exit: int) -> dict[int, int]:
    """Fewest moves from every cell to one exit, never stepping onto the other: breadth-first, outwards from the exit."""
    steps = {exit: 0}
    queue = [exit]
    for cell in queue:
        for neighbour in open_neighbours(cells, cell):
            if neighbour not in steps and neighbour != other_exit:
                steps[neighbour] = steps[cell] + 1
                queue.append(neighbour)
    return steps


def collected(step_reward: float, discount: float, steps: int, prize: float) -> float:
    """The discounted total of a walk that pays the step reward `steps` times and then the prize."""
    total, weight = 0.0, 1.0
    for _ in range(steps):
        total += weight * step_reward
        weight *= discount
    return total + weight * prize


@given(grid_worlds(), st.sampled_from([0.0, -0.04, -0.5, -2.0]), st.sampled_from([0.5, 0.9, 1.0]))
def test_value_iteration_matches_the_best_walk_worked_out_from_distances(layout, step_reward, discount):
    """With moves that always succeed and steps that never pay, the best plan is one of three:
    the shortest way to the goal, the shortest way to the pit, or wandering for ever."""
    cells, start, goal, pit = layout
    t = Tracer.none()
    world = t.grid("world", {"cells": cells})
    values = value_iteration.value_iteration(world, goal, pit, step_reward, discount, 1e-12, 300, t)
    to_goal, to_pit = steps_to(cells, goal, pit), steps_to(cells, pit, goal)
    for cell in range(world.size()):
        if cell in (goal, pit) or cells[world.row(cell)][world.col(cell)] == "#":
            continue
        plans = []
        if cell in to_goal:
            plans.append(collected(step_reward, discount, to_goal[cell], 1.0))
        if cell in to_pit:
            plans.append(collected(step_reward, discount, to_pit[cell], -1.0))
        if any(neighbour not in (goal, pit) for neighbour in open_neighbours(cells, cell)):
            if discount < 1.0:
                plans.append(step_reward / (1.0 - discount))  # the whole geometric series
            elif step_reward == 0.0:
                plans.append(0.0)
            elif not plans:
                continue  # costly steps, no discount and no exit: the value falls for ever
        expected = max(plans) if plans else 0.0
        assert abs(values[cell] - expected) < 1e-6

    path = value_iteration.greedy_path(world, values, start, goal, pit, t)
    assert path[0] == start
    assert all(after in open_neighbours(cells, before) for before, after in pairwise(path))
    to_the_goal = collected(step_reward, discount, to_goal[start], 1.0) if start in to_goal else None
    to_the_pit = collected(step_reward, discount, to_pit[start], -1.0) if start in to_pit else None
    sooner_is_better = step_reward < 0.0 or discount < 1.0
    if (
        to_the_goal is not None
        and sooner_is_better
        and (to_the_pit is None or to_the_goal - to_the_pit > 1e-6)
    ):
        # The goal is the one best plan (it always beats wandering): the policy takes a shortest way there.
        assert path[-1] == goal
        assert len(path) - 1 == to_goal[start]
    if to_the_pit is not None and values[start] - to_the_pit > 1e-6:
        assert path[-1] != pit  # something better than the pit exists, so the policy does not walk into it


def test_value_iteration_on_the_classic_world():
    t = Tracer.none()
    world = t.grid("world", {"cells": ["....", ".#..", "...."]})
    start, goal, pit = world.cell(2, 0), world.cell(0, 3), world.cell(1, 3)
    values = value_iteration.value_iteration(world, goal, pit, -0.04, 0.9, 0.001, 50, t)
    shown = [[value_iteration.hundredths(values[world.cell(r, c)]) for c in range(4)] for r in range(3)]
    assert shown == [[62, 73, 86, 100], [52, 0, 73, -100], [43, 52, 62, 52]]
    assert value_iteration.greedy_path(world, values, start, goal, pit, t) == [8, 4, 0, 1, 2, 3]


MOVES = [(-1, 0), (0, 1), (1, 0), (0, -1)]  # up, right, down, left


def arrive(cells: list[str], cell: int, move: int) -> int:
    """Where a move leads when walls and edges stop the agent in place."""
    rows, cols = len(cells), len(cells[0])
    r, c = cell // cols + MOVES[move][0], cell % cols + MOVES[move][1]
    return r * cols + c if 0 <= r < rows and 0 <= c < cols and cells[r][c] == "." else cell


def plain_q_learning(
    cells, start, goal, pit, step_reward, discount, learning_rate, epsilon, episodes, max_steps, seed
):
    """The textbook loop on a dictionary, with nothing on screen to keep up to date."""
    prng = Prng(seed)
    q = {(cell, move): 0.0 for cell in range(len(cells) * len(cells[0])) for move in range(4)}

    def worth(cell: int) -> float:
        return {goal: 1.0, pit: -1.0}.get(cell, max(q[cell, move] for move in range(4)))

    for _ in range(episodes):
        cell, steps = start, 0
        while cell not in (goal, pit) and steps < max_steps:
            if prng.next_double() < epsilon:
                move = prng.next_int(4)
            else:
                move = max(range(4), key=lambda m: q[cell, m])  # the first of the best
            arrived = arrive(cells, cell, move)
            q[cell, move] += learning_rate * (step_reward + discount * worth(arrived) - q[cell, move])
            cell, steps = arrived, steps + 1
    return q


def true_move_values(cells: list[str], goal: int, pit: int, step_reward: float, discount: float) -> dict:
    """What every move in every cell is really worth: the Bellman equation, iterated until it holds."""
    size = len(cells) * len(cells[0])
    value = [0.0] * size
    q = {}
    for _ in range(600):
        for cell in range(size):
            for move in range(4):
                arrived = arrive(cells, cell, move)
                q[cell, move] = step_reward + discount * {goal: 1.0, pit: -1.0}.get(arrived, value[arrived])
        value = [max(q[cell, move] for move in range(4)) for cell in range(size)]
    return q


def learner(cells, start, goal, pit, step_reward, discount, learning_rate, epsilon, seed):
    t = Tracer.none()
    world = t.grid("world", {"cells": cells})
    return q_learning.QLearning(
        world, start, goal, pit, step_reward, discount, learning_rate, epsilon, Prng(seed), t
    )


@given(
    grid_worlds(),
    st.sampled_from([0.0, -0.04, -0.5]),
    st.sampled_from([0.5, 0.9, 1.0]),
    st.sampled_from([0.1, 0.5, 1.0]),
    st.sampled_from([0.0, 0.2, 1.0]),
    st.integers(1, 40),
    st.integers(1, 30),
    st.integers(0, 1000),
)
def test_q_learning_matches_the_textbook_loop(
    layout, step_reward, discount, learning_rate, epsilon, episodes, max_steps, seed
):
    cells, start, goal, pit = layout
    agent = learner(cells, start, goal, pit, step_reward, discount, learning_rate, epsilon, seed)
    agent.learn(episodes, max_steps)
    expected = plain_q_learning(
        cells, start, goal, pit, step_reward, discount, learning_rate, epsilon, episodes, max_steps, seed
    )
    for (cell, move), estimate in expected.items():
        assert agent.q[cell][move] == estimate
    path = agent.greedy_path()
    assert path[0] == start
    assert all(after in open_neighbours(cells, before) for before, after in pairwise(path))


@given(
    grid_worlds(),
    st.sampled_from([0.0, -0.04, -0.5]),
    st.sampled_from([0.5, 0.9]),
    st.sampled_from([0.1, 0.5, 1.0]),
    st.sampled_from([0.0, 0.2, 1.0]),
    st.integers(0, 1000),
)
def test_q_learning_never_thinks_a_move_better_than_it_is(
    layout, step_reward, discount, learning_rate, epsilon, seed
):
    """Estimates start at zero and are pulled towards what was seen, so with steps that never pay
    no estimate can rise above the true worth of its move, or above zero where that is negative."""
    cells, start, goal, pit = layout
    agent = learner(cells, start, goal, pit, step_reward, discount, learning_rate, epsilon, seed)
    agent.learn(30, 30)
    for (cell, move), truth in true_move_values(cells, goal, pit, step_reward, discount).items():
        assert agent.q[cell][move] <= max(0.0, truth) + 1e-9


def test_q_learning_learns_the_true_values_from_random_moves():
    """Off-policy: the agent can wander at random and still learn what the best moves are worth."""
    cells = ["....", ".#..", "...."]
    start, goal, pit = 8, 3, 7
    truth = true_move_values(cells, goal, pit, -0.04, 0.9)
    for seed in (1, 2, 3):
        agent = learner(cells, start, goal, pit, -0.04, 0.9, 1.0, 1.0, seed)
        agent.learn(500, 100)
        for cell in range(12):
            if cell not in (goal, pit) and cells[cell // 4][cell % 4] == ".":
                for move in range(4):
                    assert abs(agent.q[cell][move] - truth[cell, move]) < 1e-9
        assert agent.greedy_path() == [8, 4, 0, 1, 2, 3]


def test_q_learning_without_exploring_keeps_the_first_way_it_found():
    """The two inputs of the lesson: the same world and learner, with and without random moves."""
    cells = ["....", ".#..", "....", "...."]
    start, goal, pit = 14, 1, 3
    steps = {}
    for epsilon in (0.0, 0.2):
        agent = learner(cells, start, goal, pit, -0.04, 0.9, 0.5, epsilon, 1)
        agent.learn(64, 100)
        path = agent.greedy_path()
        assert path[-1] == goal
        steps[epsilon] = len(path) - 1
    assert steps == {0.0: 6, 0.2: 4}


# -- Nim -------------------------------------------------------------------------------


@cache
def mover_wins(stones: int, max_take: int) -> bool:
    """Can the player to move force a win? The definition, tried on every move."""
    return any(not mover_wins(stones - take, max_take) for take in range(1, min(max_take, stones) + 1))


def positions(root):
    """Every position of a search tree, parents before children."""
    found = [root]
    for position in found:
        found.extend(position.children)
    return found


@given(
    st.integers(1, 8),
    st.integers(1, 4),
    st.sampled_from([0.0, 0.5, 1.4, 3.0]),
    st.integers(1, 80),
    st.integers(0, 3),
    st.integers(0, 1000),
)
def test_tree_search_keeps_its_books(stones, max_take, exploration, iterations, shown, seed):
    search = tree_search.TreeSearch(stones, max_take, exploration, Prng(seed), Tracer.none())
    take = search.search(iterations, shown)
    root = search.root
    assert root.visits == iterations
    assert len(positions(root)) <= iterations + 1  # an iteration adds at most one position
    for position in positions(root):
        assert len(position.children) <= min(max_take, position.stones)
        for k, child in enumerate(position.children):
            assert child.stones == position.stones - (k + 1)
            assert child.mover == 1 - position.mover
            assert child.visits >= 1
        through = sum(child.visits for child in position.children)
        lost_below = sum(child.visits - child.wins for child in position.children)
        if position.stones == 0:
            assert position.wins == position.visits  # whoever took the last stone won every time
        elif position is root:
            assert position.visits == through
            assert position.wins == lost_below
        else:
            assert position.visits == 1 + through  # its own random game, then one child per visit
            assert position.wins - lost_below in (0, 1)
    most = max(child.visits for child in root.children)
    assert root.children[take - 1].visits == most
    assert all(child.visits < most for child in root.children[: take - 1])  # the first of the most visited


@given(st.integers(1, 8), st.integers(1, 3), st.integers(0, 49))
def test_tree_search_finds_a_winning_move_when_there_is_one(stones, max_take, seed):
    """Checked beforehand for every combination that can be drawn here, so this cannot fail by bad luck."""
    take = tree_search.TreeSearch(stones, max_take, 1.4, Prng(seed), Tracer.none()).search(400, 0)
    assert 1 <= take <= min(max_take, stones)
    if mover_wins(stones, max_take):
        assert not mover_wins(stones - take, max_take)


def test_tree_search_without_the_bonus_can_settle_on_a_losing_move():
    """The input of the lesson: with five stones taking 1 wins, but a search that never explores takes 2."""
    assert tree_search.TreeSearch(5, 3, 0.0, Prng(2), Tracer.none()).search(50, 6) == 2
    assert tree_search.TreeSearch(5, 3, 1.4, Prng(2), Tracer.none()).search(50, 6) == 1


@given(st.floats(1e-6, 1e6))
def test_square_root_by_newton_agrees_with_the_library(x):
    assert abs(tree_search.square_root(x) - math.sqrt(x)) <= 1e-12 * math.sqrt(x)
