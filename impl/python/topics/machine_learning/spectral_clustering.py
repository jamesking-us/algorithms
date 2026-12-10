"""Spectral clustering: split a similarity graph in two by the signs of its Fiedler vector.

Join every point to its k nearest neighbours. The graph Laplacian L = D - W (degrees on the diagonal, minus
one for every edge) measures how much a labelling of the nodes changes across edges: x . L x is the sum of
(x_i - x_j)^2 over the edges. The constant vector scores 0. The unit vector at right angles to it with the
smallest score, the Fiedler vector, changes as little as possible along edges, so it is high on one tightly
linked part of the graph and low on the other, and its signs cut the graph where few edges cross. Power
iteration finds it: multiplying by c I - L, with c at least the largest eigenvalue of L, makes it the
direction that grows fastest once the constant direction is taken out at every step.
"""

import math

from algoviz import Prng, TracedGraph, TracedPlot, Tracer


def nearest_neighbour_edges(points: list[tuple[float, float]], k: int) -> list[tuple[int, int]]:
    """Edges (i, j), i < j, wherever j is among the k nearest points of i or i among those of j.

    Ties in distance go to the point that comes first.
    """
    n = len(points)
    linked = [[False] * n for _ in range(n)]
    for i in range(n):
        order = []
        for j in range(n):
            if j != i:
                dx = points[i][0] - points[j][0]
                dy = points[i][1] - points[j][1]
                order.append((dx * dx + dy * dy, j))
        order.sort()
        for _, j in order[:k]:
            linked[i][j] = True
            linked[j][i] = True
    return [(i, j) for i in range(n) for j in range(i + 1, n) if linked[i][j]]


def deflate_and_normalise(v: list[float]) -> None:
    """Take out the constant direction (subtract the mean) and scale to length 1."""
    mean = 0.0
    for x in v:
        mean += x
    mean /= len(v)
    length = 0.0
    for i in range(len(v)):
        v[i] -= mean
        length += v[i] * v[i]
    length = math.sqrt(length)
    if length > 0.0:
        for i in range(len(v)):
            v[i] /= length


def rayleigh(v: list[float], edges: list[tuple[int, int]]) -> float:
    """v . L v for a unit vector v: the sum of (v_i - v_j)^2 over the edges, the cut this labelling makes."""
    total = 0.0
    for i, j in edges:
        d = v[i] - v[j]
        total += d * d
    return total


def show(graph: TracedGraph, chart: TracedPlot, t: Tracer, v: list[float], edges: list[tuple[int, int]], iteration: int) -> None:
    t.set("iteration", iteration)
    for i in range(len(v)):
        graph.set_value(i, v[i])
    estimate = rayleigh(v, edges)
    t.set("v . L v", estimate)
    chart.add("v . L v", iteration, estimate)


def fiedler_vector(
    graph: TracedGraph, chart: TracedPlot, t: Tracer, seed: int, max_iterations: int, shown: int, every: int,
    tolerance: float,
) -> list[float]:
    """Power iteration with c I - L, keeping the vector at right angles to the constant vector.

    The first `shown` multiplications are shown, then one in `every`, and the last.
    """
    n = graph.size()
    edges = [(u, v) for u, v, _ in graph.edges()]
    neighbours = [[] for _ in range(n)]
    for u, v in edges:
        neighbours[u].append(v)
        neighbours[v].append(u)
    shift = 0.0  # c = twice the largest degree: no eigenvalue of L is larger
    for i in range(n):
        shift = max(shift, 2.0 * len(neighbours[i]))
    t.set("c", shift)
    prng = Prng(seed)
    v = [0.0] * n
    for i in range(n):
        v[i] = 2.0 * prng.next_double() - 1.0
    deflate_and_normalise(v)
    show(graph, chart, t, v, edges, 0)
    iteration = 0
    while iteration < max_iterations:
        iteration += 1
        w = [0.0] * n
        for i in range(n):
            total = (shift - len(neighbours[i])) * v[i]  # (c I - L) v, one row at a time
            for j in neighbours[i]:
                total += v[j]
            w[i] = total
        deflate_and_normalise(w)
        change = 0.0
        for i in range(n):
            change += (w[i] - v[i]) * (w[i] - v[i])
        v = w
        settled = change < tolerance * tolerance
        if iteration <= shown or iteration % every == 0 or settled or iteration == max_iterations:
            show(graph, chart, t, v, edges, iteration)
        if settled:
            break
        if iteration == shown and shown < max_iterations:
            t.note(f"Skipping ahead: showing one multiplication in {every}")
    return v


def split(graph: TracedGraph, t: Tracer, v: list[float]) -> list[int]:
    """Cluster 1 where the Fiedler vector is at least 0, cluster 2 where it is negative; mark the edges cut."""
    side = [0 if x >= 0.0 else 1 for x in v]
    for i in range(len(v)):
        graph.mark_node(i, "visited" if side[i] == 0 else "done")
    cut = 0
    for u, w, _ in graph.edges():
        if side[u] != side[w]:
            graph.mark_edge(u, w, "rejected")
            cut += 1
    t.set("edges cut", cut)
    return side


def run(input: dict, t: Tracer) -> None:
    t.legend("visited", "Cluster 1")
    t.legend("done", "Cluster 2")
    t.legend("rejected", "Cut")
    box = input["plane"]
    points = [(float(x), float(y)) for x, y in input["points"]]
    edges = nearest_neighbour_edges(points, input["k"])
    width = box["x_max"] - box["x_min"]
    height = box["y_max"] - box["y_min"]
    nodes = []
    for i, (x, y) in enumerate(points):
        nodes.append({"label": chr(ord("A") + i), "x": (x - box["x_min"]) / width, "y": (box["y_max"] - y) / height})
    graph = t.graph("neighbours", {"directed": False, "nodes": nodes, "edges": [[u, v] for u, v in edges]})
    chart = t.plot("cut size", ["v . L v"], "iteration", "v . L v")
    v = fiedler_vector(graph, chart, t, input["seed"], input["max_iterations"], input["shown"], input["every"], input["tolerance"])
    split(graph, t, v)
