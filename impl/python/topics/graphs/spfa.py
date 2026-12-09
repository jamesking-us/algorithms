"""Shortest Path Faster Algorithm: Bellman-Ford that relaxes only the edges out of nodes whose cost just went down."""

from algoviz import TracedGraph, Tracer

INFINITY = float("inf")


def spfa(g: TracedGraph, t: Tracer, source: int) -> list[float] | None:
    """Return the cost of the cheapest route from source to each node (infinity if none),
    or None if a negative cycle can be reached from source."""
    n = g.size()
    dist = [INFINITY] * n
    parent = [-1] * n
    edges_on_route = [0] * n  # how many edges the route that set each cost has
    hops = t.table("hops", ["edges"], [g.label(u) for u in range(n)])
    queue = t.queue("queue", of="g")
    waiting = [False] * n  # whether the node is in the queue

    dist[source] = 0
    g.set_value(source, 0)
    hops.set(0, source, 0)
    g.mark_node(source, "frontier")
    queue.push(source)
    waiting[source] = True
    relaxations = 0

    while not queue.empty():
        u = queue.pop()
        waiting[u] = False
        g.mark_node(u, "active")
        for v in g.neighbors(u):
            weight = g.weight(u, v)
            if dist[u] + weight < dist[v]:
                if parent[v] != u:
                    if parent[v] != -1:
                        g.mark_edge(parent[v], v, "idle")
                    g.mark_edge(u, v, "tree")
                    parent[v] = u
                dist[v] = dist[u] + weight
                g.set_value(v, dist[v])
                edges_on_route[v] = edges_on_route[u] + 1
                hops.set(0, v, edges_on_route[v])
                relaxations += 1
                t.set("relaxations", relaxations)
                if edges_on_route[v] >= n:
                    # A route with n edges visits some node twice, and going round that cycle made it cheaper.
                    mark_negative_cycle(g, v, parent)
                    t.note(
                        "Negative cycle: a route of as many edges as there are nodes got cheaper by going round a loop"
                    )
                    return None
                if not waiting[v]:
                    queue.push(v)
                    waiting[v] = True
                    g.mark_node(v, "frontier")
        g.mark_node(u, "visited")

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
    spfa(t.graph("g", input["graph"]), t, input["source"])
