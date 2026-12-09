"""Prim's algorithm: grow a minimum spanning tree outwards from one node."""

from algoviz import TracedGraph, Tracer

INFINITY = float("inf")


def prim(g: TracedGraph, t: Tracer, start: int) -> list[int]:
    """Return each node's parent in a minimum spanning tree of start's component.

    The tree's edges are (parent[v], v). The start node and unreachable nodes have parent -1.
    """
    cost = [INFINITY] * g.size()  # the cheapest known edge joining each node to the tree
    parent = [-1] * g.size()
    in_tree = [False] * g.size()
    frontier = t.priority_queue("frontier", of="g")
    total = 0

    cost[start] = 0
    g.set_value(start, 0)
    g.mark_node(start, "frontier")
    frontier.push(start, 0)

    while not frontier.empty():
        u = frontier.pop()
        if in_tree[u]:
            continue  # a stale entry: u joined the tree earlier by a cheaper edge
        in_tree[u] = True
        g.mark_node(u, "active")
        if parent[u] != -1:
            g.mark_edge(parent[u], u, "tree")
            total += cost[u]
            t.set("total weight", total)
        for v in g.neighbors(u):
            weight = g.weight(u, v)
            if not in_tree[v] and weight < cost[v]:
                cost[v] = weight
                parent[v] = u
                g.set_value(v, weight)
                g.mark_node(v, "frontier")
                frontier.push(v, weight)
        g.mark_node(u, "done")
    return parent


def run(input: dict, t: Tracer) -> None:
    prim(t.graph("g", input["graph"]), t, input["start"])
