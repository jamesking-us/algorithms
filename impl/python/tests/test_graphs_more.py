"""More graph topics, checked against independent reference implementations and certificates."""

from itertools import product

from hypothesis import given
from hypothesis import strategies as st

from algoviz import Prng, Tracer
from fuzzing.graphs import map_start_and_goal
from fuzzing.graphs_more import maybe_bipartite_graph, weighted_graph
from topics.graphs import bipartite_check, floyd_warshall, greedy_best_first_search

# -- greedy best-first search ----------------------------------------------------------


def reference_grid_distance(cells: list[str], start: list[int], goal: list[int]) -> int:
    """Steps from start to goal by repeatedly relaxing every pair of adjacent open cells (-1 if no route)."""
    rows, cols = len(cells), len(cells[0])
    far = rows * cols
    dist = [[far] * cols for _ in range(rows)]
    dist[start[0]][start[1]] = 0
    for _ in range(rows * cols):
        for r in range(rows):
            for c in range(cols):
                if cells[r][c] == "#":
                    continue
                for nr, nc in ((r - 1, c), (r, c + 1), (r + 1, c), (r, c - 1)):
                    if 0 <= nr < rows and 0 <= nc < cols and cells[nr][nc] != "#":
                        dist[r][c] = min(dist[r][c], dist[nr][nc] + 1)
    return dist[goal[0]][goal[1]] if dist[goal[0]][goal[1]] < far else -1


@given(seed=st.integers(0, 2**32))
def test_greedy_best_first_finds_a_path_exactly_when_one_exists(seed):
    input = map_start_and_goal(Prng(seed))
    t = Tracer.none()
    grid = t.grid("grid", input["grid"])
    start, goal = grid.cell(*input["start"]), grid.cell(*input["goal"])
    path = greedy_best_first_search.greedy_best_first_search(grid, t, start, goal)
    shortest = reference_grid_distance(input["grid"]["cells"], input["start"], input["goal"])
    if shortest == -1:
        assert path == []
        return
    assert path[0] == start and path[-1] == goal
    assert len(path) == len(set(path))  # it never visits a cell twice
    assert len(path) - 1 >= shortest  # a real path, though not always a shortest one
    for u, v in zip(path, path[1:]):
        assert abs(grid.row(u) - grid.row(v)) + abs(grid.col(u) - grid.col(v)) == 1
        assert not grid.is_wall(grid.row(v), grid.col(v))


def test_greedy_best_first_can_return_a_longer_path():
    """The `wrong-turn` preset: the estimate lures the search around the long side of the wall."""
    cells = ["............", ".....#......", ".....#......", ".....#......", ".....#......", ".....######.",
             "............"]
    t = Tracer.none()
    grid = t.grid("grid", {"cells": cells})
    path = greedy_best_first_search.greedy_best_first_search(grid, t, grid.cell(1, 1), grid.cell(4, 10))
    assert len(path) - 1 == 18
    assert reference_grid_distance(cells, [1, 1], [4, 10]) == 14


# -- Floyd-Warshall --------------------------------------------------------------------


def reference_distances_from(spec: dict, source: int) -> list[float | None]:
    """Cheapest route costs from one source by relaxing every edge n times (Bellman-Ford)."""
    n = len(spec["nodes"])
    cost: list[float | None] = [None] * n
    cost[source] = 0
    triples = [(e[0], e[1], e[2]) for e in spec["edges"]]
    if not spec["directed"]:
        triples += [(v, u, w) for u, v, w in triples]
    for _ in range(n):
        for u, v, w in triples:
            if cost[u] is not None and (cost[v] is None or cost[u] + w < cost[v]):
                cost[v] = cost[u] + w
    return cost


@given(seed=st.integers(0, 2**32))
def test_floyd_warshall_against_bellman_ford_from_every_node(seed):
    spec = weighted_graph(Prng(seed))["graph"]
    t = Tracer.none()
    dist = floyd_warshall.floyd_warshall(t.graph("g", spec), t)
    assert dist == [reference_distances_from(spec, source) for source in range(len(spec["nodes"]))]


# -- bipartite check -------------------------------------------------------------------


def can_be_split_by_brute_force(n: int, edges: list[list[int]]) -> bool:
    """Try every one of the 2^n ways to put the nodes on two sides."""
    return any(all(sides[u] != sides[v] for u, v in edges) for sides in product((0, 1), repeat=n))


@given(seed=st.integers(0, 2**32))
def test_bipartite_check_returns_a_certificate_either_way(seed):
    spec = maybe_bipartite_graph(Prng(seed))["graph"]
    n, edges = len(spec["nodes"]), spec["edges"]
    t = Tracer.none()
    side, cycle = bipartite_check.bipartite_check(t.graph("g", spec), t)
    assert (cycle == []) == can_be_split_by_brute_force(n, edges)
    if not cycle:
        assert all(s in (0, 1) for s in side)
        assert all(side[u] != side[v] for u, v in edges)  # the split itself proves the answer
    else:
        joined = {(u, v) for u, v in edges} | {(v, u) for u, v in edges}
        assert len(cycle) % 2 == 1 and len(set(cycle)) == len(cycle)
        assert all((cycle[k - 1], cycle[k]) in joined for k in range(len(cycle)))  # k = 0 closes the cycle
