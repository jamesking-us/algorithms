"""Bipartite check: try to split the nodes into two sides so that every edge crosses between them."""

from algoviz import TracedGraph, Tracer


def bipartite_check(g: TracedGraph, t: Tracer) -> tuple[list[int], list[int]]:
    """Return (side, cycle). If the graph is bipartite, side[u] is 0 or 1 and cycle is empty.

    Otherwise cycle lists the nodes of a cycle of odd length, which proves that no split exists.
    """
    side = [-1] * g.size()
    parent = [-1] * g.size()
    queue = t.queue("queue", of="g")

    for start in range(g.size()):
        if side[start] != -1:
            continue  # already coloured as part of an earlier component
        side[start] = 0
        g.set_value(start, 0)
        g.mark_node(start, "frontier")
        queue.push(start)
        while not queue.empty():
            u = queue.pop()
            g.mark_node(u, "active")
            for v in g.neighbors(u):
                if side[v] == -1:
                    side[v] = 1 - side[u]  # a neighbour must go on the other side
                    parent[v] = u
                    g.set_value(v, side[v])
                    g.mark_edge(u, v, "tree")
                    g.mark_node(v, "frontier")
                    queue.push(v)
                elif side[v] == side[u]:
                    cycle = odd_cycle(g, parent, u, v)
                    t.note(f"{g.label(u)} and {g.label(v)} are joined but on the same side: not bipartite")
                    return side, cycle
            g.mark_node(u, "visited")

    t.note("Every edge joins side 0 to side 1: the graph is bipartite")
    return side, []


def odd_cycle(g: TracedGraph, parent: list[int], u: int, v: int) -> list[int]:
    """Two nodes on the same side are at the same depth: climb from both until the climbs meet."""
    up_from_u = [u]
    up_from_v = [v]
    g.mark_edge(u, v, "path")
    while u != v:
        g.mark_edge(u, parent[u], "path")
        g.mark_edge(v, parent[v], "path")
        u = parent[u]
        v = parent[v]
        up_from_u.append(u)
        up_from_v.append(v)
    return up_from_u + up_from_v[-2::-1]


def run(input: dict, t: Tracer) -> None:
    bipartite_check(t.graph("g", input["graph"]), t)
