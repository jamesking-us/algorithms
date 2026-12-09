"""Floyd-Warshall: shortest distances between every pair of nodes, allowing one more stopover at a time."""

from algoviz import TracedGraph, TracedGrid, Tracer


def floyd_warshall(g: TracedGraph, t: Tracer) -> list[list[int | None]]:
    """Return the length of a shortest route from each node to each node (None if there is none)."""
    n = g.size()
    labels = [g.label(u) for u in range(n)]
    dist = t.table("dist", labels, labels)  # row: from, column: to
    known = [[False] * n for _ in range(n)]  # known[i][j]: some route from i to j has been found

    for u in range(n):
        for v in range(n):
            if u == v:
                known[u][u] = True
                dist.set(u, u, 0)
            else:
                dist.set_text(u, v, "∞")  # no route known yet
    for u, v, weight in g.edges():
        shorten(dist, known, u, v, int(weight))
        if not g.directed:
            shorten(dist, known, v, u, int(weight))

    for k in range(n):
        g.mark_node(k, "active")  # from now on routes may also pass through k
        for i in range(n):
            if i == k or not known[i][k]:
                continue  # no route from i to k, so none from i through k
            to_k = dist.get(i, k)
            for j in range(n):
                if j == k or not known[k][j]:
                    continue
                from_k = dist.get(k, j)
                shorten(dist, known, i, j, to_k + from_k)
        g.mark_node(k, "visited")

    return [[dist.value(i, j) if known[i][j] else None for j in range(n)] for i in range(n)]


def shorten(dist: TracedGrid, known: list[list[bool]], i: int, j: int, length: int) -> None:
    """Record a route from i to j of this length if it beats the best one known."""
    if not known[i][j] or length < dist.value(i, j):
        known[i][j] = True
        dist.set(i, j, length)


def run(input: dict, t: Tracer) -> None:
    floyd_warshall(t.graph("g", input["graph"]), t)
