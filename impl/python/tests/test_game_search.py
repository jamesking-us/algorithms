"""Game and planning search topics checked against independent reference implementations."""

from itertools import product

from hypothesis import given
from hypothesis import strategies as st

from algoviz import Tracer
from topics.game_search import alpha_beta_pruning, constraint_satisfaction, minimax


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
    return any(all(choice[u] != choice[v] for u, v in borders) for choice in product(range(colours), repeat=regions))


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
