"""Graph topics checked against independent reference implementations."""

from hypothesis import given
from hypothesis import strategies as st

from algoviz import Prng, Tracer
from algoviz.generate import random_graph
from topics.graphs import breadth_first_search as bfs


def reference_distances(spec: dict, source: int) -> list[int]:
    """Shortest edge counts by repeated relaxation (Bellman-Ford style), not a queue."""
    n = len(spec["nodes"])
    dist = [-1] * n
    dist[source] = 0
    pairs = [(e[0], e[1]) for e in spec["edges"]]
    if not spec["directed"]:
        pairs += [(v, u) for u, v in pairs]
    for _ in range(n):
        for u, v in pairs:
            if dist[u] != -1 and (dist[v] == -1 or dist[u] + 1 < dist[v]):
                dist[v] = dist[u] + 1
    return dist


@given(seed=st.integers(0, 2**32), directed=st.booleans())
def test_bfs_distances(seed, directed):
    prng = Prng(seed)
    spec = random_graph(prng, directed=directed)
    source = prng.next_int(len(spec["nodes"]))
    t = Tracer.none()
    assert bfs.breadth_first_search(t.graph("g", spec), t, source) == reference_distances(spec, source)


def reference_costs(spec: dict, source: int) -> list[float]:
    """Cheapest route costs by repeated relaxation of every edge (Bellman-Ford)."""
    n = len(spec["nodes"])
    cost = [float("inf")] * n
    cost[source] = 0
    triples = [(e[0], e[1], e[2]) for e in spec["edges"]]
    if not spec["directed"]:
        triples += [(v, u, w) for u, v, w in triples]
    for _ in range(n):
        for u, v, w in triples:
            cost[v] = min(cost[v], cost[u] + w)
    return cost


@given(seed=st.integers(0, 2**32), directed=st.booleans())
def test_dijkstra_costs(seed, directed):
    from topics.graphs import dijkstra

    prng = Prng(seed)
    spec = random_graph(prng, directed=directed, weighted=True)
    source = prng.next_int(len(spec["nodes"]))
    t = Tracer.none()
    assert dijkstra.dijkstra(t.graph("g", spec), t, source) == reference_costs(spec, source)


def reference_grid_distance(cells: list[str], start: list[int], goal: list[int]) -> int:
    """Steps from start to goal by repeatedly relaxing every pair of adjacent open cells."""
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
def test_a_star_finds_a_shortest_path(seed):
    from fuzzing.graphs import map_start_and_goal
    from topics.graphs import a_star

    input = map_start_and_goal(Prng(seed))
    cells = input["grid"]["cells"]
    t = Tracer.none()
    grid = t.grid("grid", input["grid"])
    start, goal = grid.cell(*input["start"]), grid.cell(*input["goal"])
    path = a_star.a_star(grid, t, start, goal)
    expected = reference_grid_distance(cells, input["start"], input["goal"])
    if expected == -1:
        assert path == []
        return
    assert len(path) - 1 == expected
    assert path[0] == start and path[-1] == goal
    for u, v in zip(path, path[1:]):
        assert abs(grid.row(u) - grid.row(v)) + abs(grid.col(u) - grid.col(v)) == 1
        assert not grid.is_wall(grid.row(v), grid.col(v))
