"""Brandes' algorithm: how often each node lies on the shortest paths between two others, from one breadth-first search per node."""

from algoviz import TracedGraph, TracedGrid, TracedQueue, TracedStack, Tracer

DISTANCE, PATHS, DEPENDENCY = 0, 1, 2  # the rows of the table


def betweenness(g: TracedGraph, counts: TracedGrid, t: Tracer, shown: int) -> list[float]:
    """Return the betweenness centrality of every node of an unweighted, undirected graph.

    The search from each source is shown step by step for the first `shown` sources; for the others
    only the totals are.
    """
    n = g.size()
    centrality = [0.0] * n
    for v in range(n):
        g.set_value(v, 0)
    queue = t.queue("queue", of="g")
    order = t.stack("order", of="g")
    for s in range(n):
        if s == shown:
            t.note("The other sources work the same way. From here on only the totals are shown")
            for v in range(n):
                for row in (DISTANCE, PATHS, DEPENDENCY):
                    counts.clear(row, v)
        t.set("source", g.label(s))
        if s >= shown:
            t.pause()
        dependency = single_source(g, counts, queue, order, s)
        if s >= shown:
            t.resume()
        for v in range(n):
            if v != s and dependency[v] > 0:
                centrality[v] += dependency[v]
                g.set_value(v, centrality[v])
    # Each pair u, v was counted twice: once from u and once from v.
    for v in range(n):
        centrality[v] /= 2
        g.set_value(v, centrality[v])
    t.note("Every pair was counted from both ends, so each total is halved")
    highest = 0.0
    for v in range(n):
        highest = max(highest, centrality[v])
    for v in range(n):
        if highest > 0 and centrality[v] == highest:
            g.mark_node(v, "target")
    return centrality


def single_source(g: TracedGraph, counts: TracedGrid, queue: TracedQueue, order: TracedStack, s: int) -> list[float]:
    """Breadth-first search from s, then the dependency of s on every node, farthest nodes first."""
    n = g.size()
    distance = [-1] * n
    paths = [0] * n  # the number of shortest paths from s
    dependency = [0.0] * n
    before = [[] for _ in range(n)]  # the nodes just before each node on its shortest paths from s
    for v in range(n):
        counts.clear(DISTANCE, v)
        counts.set(PATHS, v, 0)
        counts.set_real(DEPENDENCY, v, 0.0)

    g.mark_node(s, "pivot")
    distance[s] = 0
    paths[s] = 1
    counts.set(DISTANCE, s, 0)
    counts.set(PATHS, s, 1)
    queue.push(s)
    while not queue.empty():
        v = queue.pop()
        order.push(v)
        if v != s:
            g.mark_node(v, "visited")
        for w in g.neighbors(v):
            if distance[w] < 0:
                distance[w] = distance[v] + 1
                counts.set(DISTANCE, w, distance[w])
                g.mark_node(w, "frontier")
                queue.push(w)
            if distance[w] == distance[v] + 1:
                paths[w] += paths[v]  # every shortest path to v, extended by the edge to w
                counts.set(PATHS, w, paths[w])
                before[w].append(v)
                g.mark_edge(v, w, "tree")

    # Farthest first: when w leaves the stack, everything after it on a shortest path has been counted.
    while not order.empty():
        w = order.pop()
        counts.set_real(DEPENDENCY, w, dependency[w])
        for v in before[w]:
            dependency[v] += paths[v] / paths[w] * (1.0 + dependency[w])
        if w != s:
            g.mark_node(w, "done")

    for v in range(n):
        g.mark_node(v, "idle")
        for w in before[v]:
            g.mark_edge(w, v, "idle")
    return dependency


def run(input: dict, t: Tracer) -> None:
    t.legend("pivot", "Source")
    t.legend("target", "Most central")
    g = t.graph("g", input["graph"])
    labels = [g.label(v) for v in range(g.size())]
    counts = t.table("counts", ["distance", "paths", "dependency"], labels)
    betweenness(g, counts, t, input["shown"])
