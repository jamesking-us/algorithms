"""Kruskal's algorithm: build a minimum spanning tree from the cheapest edges that close no cycle."""

from algoviz import TracedGraph, Tracer


def kruskal(g: TracedGraph, t: Tracer) -> list[tuple[int, int, float]]:
    """Return the edges of a minimum spanning forest, in the order they were chosen."""
    edges = g.edges()
    by_weight = sorted(range(len(edges)), key=lambda k: (edges[k][2], k))  # ties keep input order
    leader = list(range(g.size()))  # union-find: follow leader[] upwards to reach a tree's root
    size = [1] * g.size()
    chosen = []
    total = 0

    for k in by_weight:
        u, v, weight = edges[k]
        g.inspect(u, v)
        root_u, root_v = find(leader, u), find(leader, v)
        if root_u == root_v:
            g.mark_edge(u, v, "rejected")  # u and v are already joined: this edge would close a cycle
            continue
        union(leader, size, root_u, root_v)
        chosen.append(edges[k])
        g.mark_edge(u, v, "tree")
        total += weight
        t.set("total weight", total)
    return chosen


def find(leader: list[int], x: int) -> int:
    """Return the root of x's tree, pointing everything on the way straight at it."""
    if leader[x] != x:
        leader[x] = find(leader, leader[x])
    return leader[x]


def union(leader: list[int], size: list[int], a: int, b: int) -> None:
    """Join the trees rooted at a and b, hanging the smaller under the larger."""
    if size[a] < size[b]:
        a, b = b, a
    leader[b] = a
    size[a] += size[b]


def run(input: dict, t: Tracer) -> None:
    kruskal(t.graph("g", input["graph"]), t)
