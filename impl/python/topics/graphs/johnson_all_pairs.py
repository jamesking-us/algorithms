"""Johnson's algorithm: all-pairs shortest paths on a sparse graph, by making every weight non-negative and running Dijkstra from each node."""

from algoviz import TracedGraph, TracedPriorityQueue, Tracer

W, NEW_W = 0, 1  # the two rows of the weights table


def potentials(g: TracedGraph, t: Tracer, q: int) -> list[int] | None:
    """Bellman-Ford from the new node q: return h, the cost of the cheapest route from q to each node.

    Returns None if the graph has a negative cycle. q reaches every node, so every h is known.
    """
    n = g.size()
    h = [0] * n
    reached = [False] * n
    parent = [-1] * n
    reached[q] = True
    g.set_value(q, 0)
    g.mark_node(q, "active")

    for number in range(1, n + 1):
        t.set("pass", number)
        improved = False
        for u, v, weight in g.edges():
            g.inspect(u, v)
            if reached[u] and (not reached[v] or h[u] + weight < h[v]):
                parent[v] = u
                if number == n:
                    # A cheapest route has at most n - 1 edges, so only a negative cycle explains this.
                    mark_negative_cycle(g, v, parent)
                    t.note("Negative cycle: every trip round it lowers the cost, so shortest paths do not exist")
                    return None
                reached[v] = True
                h[v] = h[u] + int(weight)
                g.set_value(v, h[v])
                improved = True
        if not improved:
            break  # a whole pass changed nothing, so no later pass can either
    g.mark_node(q, "rejected")  # q has done its work
    return h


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


def dijkstra(g: TracedGraph, frontier: TracedPriorityQueue, source: int) -> list[int]:
    """Return the cost of the cheapest route from source to each node, or -1 where there is none.

    No weight may be negative.
    """
    dist = [-1] * g.size()
    done = [False] * g.size()

    dist[source] = 0
    g.set_value(source, 0)
    g.mark_node(source, "frontier")
    frontier.push(source, 0)

    while not frontier.empty():
        u = frontier.pop()
        if done[u]:
            continue  # a stale entry: u was settled earlier by a cheaper route
        done[u] = True
        g.mark_node(u, "active")
        for v in g.neighbors(u):
            candidate = dist[u] + int(g.weight(u, v))
            if dist[v] == -1 or candidate < dist[v]:
                dist[v] = candidate
                g.set_value(v, candidate)
                g.mark_node(v, "frontier")
                frontier.push(v, candidate)
        g.mark_node(u, "done")
    return dist


def johnson(graph: dict, new_node: dict, t: Tracer) -> list[list[int | None]] | None:
    """Return the cost of the cheapest route from each node to each node (None where there is none).

    `graph` is a directed graph in the standard input shape; its weights may be negative.
    Returns None if it has a negative cycle.
    """
    n = len(graph["nodes"])
    edges = [(int(u), int(v), int(weight)) for u, v, weight in graph["edges"]]

    # 1. Add a node with an edge of weight 0 to every other node, and measure from it.
    g = t.graph("g", with_new_node(graph, new_node))
    h = potentials(g, t, n)
    if h is None:
        return None

    # 2. Reweight: an edge u → v gains h(u) and loses h(v). No weight is negative afterwards.
    if all(h[v] == 0 for v in range(n)):
        t.note("No edge is negative, so every h is 0 and reweighting changes nothing")
    weights = t.table("weights", ["w", "w'"], [f"{g.label(u)}→{g.label(v)}" for u, v, _ in edges])
    new_edges = []
    for k, (u, v, weight) in enumerate(edges):
        weights.set(W, k, weight)
        weights.set(NEW_W, k, weight + h[u] - h[v])
        new_edges.append([u, v, weight + h[u] - h[v]])
    reweighted = t.graph("reweighted", {"directed": True, "nodes": graph["nodes"], "edges": new_edges})

    # 3. Dijkstra from every node of the reweighted graph, and take the change back out of each distance.
    frontier = t.priority_queue("frontier", of="reweighted")
    labels = [g.label(v) for v in range(n)]
    dist = t.table("dist", labels, labels)  # row: from, column: to
    result: list[list[int | None]] = [[None] * n for _ in range(n)]
    shown = [False] * n
    for source in range(n):
        t.set("source", labels[source])
        if source == 1:
            t.note("The other sources run Dijkstra in the same way: from here on only its results are shown")
        if source >= 1:
            t.pause()
        reached = dijkstra(reweighted, frontier, source)
        if source >= 1:
            t.resume()
            for v in range(n):
                if reached[v] != -1:
                    reweighted.set_value(v, reached[v])
                    if not shown[v]:
                        reweighted.mark_node(v, "done")
                elif shown[v]:
                    reweighted.set_value(v, None)
                    reweighted.mark_node(v, "idle")
        if source == 0:
            t.note(
                "Every route from u to v changed by the same amount, h(u) − h(v). "
                "Take it back out: distance = reweighted distance − h(u) + h(v)"
            )
        for v in range(n):
            shown[v] = reached[v] != -1
            if reached[v] != -1:
                result[source][v] = reached[v] - h[source] + h[v]
                dist.set(source, v, reached[v] - h[source] + h[v])
    return result


def with_new_node(graph: dict, new_node: dict) -> dict:
    """The graph and one more node, which has an edge of weight 0 to every other node."""
    n = len(graph["nodes"])
    spokes = [[n, v, 0] for v in range(n)]
    return {"directed": True, "nodes": graph["nodes"] + [new_node], "edges": spokes + graph["edges"]}


def run(input: dict, t: Tracer) -> None:
    johnson(input["graph"], input["new_node"], t)
