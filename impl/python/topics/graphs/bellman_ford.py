"""Bellman-Ford: cheapest routes from one source when edge weights may be negative."""

from algoviz import TracedGraph, Tracer

INFINITY = float("inf")


def bellman_ford(g: TracedGraph, t: Tracer, source: int) -> list[float] | None:
    """Return the cost of the cheapest route from source to each node (infinity if none),
    or None if a negative cycle can be reached from source."""
    n = g.size()
    dist = [INFINITY] * n
    parent = [-1] * n

    dist[source] = 0
    g.set_value(source, 0)
    g.mark_node(source, "frontier")

    for number in range(1, n + 1):
        t.set("pass", number)
        improved = False
        for u, v, weight in g.edges():
            g.inspect(u, v)
            if dist[u] + weight < dist[v]:
                if number == n:
                    # A cheapest route has at most n - 1 edges, so only a negative cycle explains this.
                    parent[v] = u
                    mark_negative_cycle(g, v, parent)
                    t.note("Negative cycle: every trip round it lowers the cost, so no cheapest route exists")
                    return None
                if dist[v] == INFINITY:
                    g.mark_node(v, "frontier")
                if parent[v] != u:
                    if parent[v] != -1:
                        g.mark_edge(parent[v], v, "idle")
                    g.mark_edge(u, v, "tree")
                    parent[v] = u
                dist[v] = dist[u] + weight
                g.set_value(v, dist[v])
                improved = True
        if not improved:
            break  # a whole pass changed nothing, so no later pass can either

    for v in range(n):
        if dist[v] < INFINITY:
            g.mark_node(v, "done")
    return dist


def mark_negative_cycle(g: TracedGraph, v: int, parent: list[int]) -> None:
    """Walk back from v along the edges that set each cost; after n steps the walk is inside the cycle."""
    start = v
    for _ in range(g.size()):
        start = parent[start]
    node = start
    while True:
        g.mark_node(node, "path")
        g.mark_edge(parent[node], node, "path")
        node = parent[node]
        if node == start:
            break


def run(input: dict, t: Tracer) -> None:
    bellman_ford(t.graph("g", input["graph"]), t, input["source"])
