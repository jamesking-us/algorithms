"""Depth-first search: follow one route as far as it goes, then back up and try the next."""

from algoviz import TracedGraph, TracedList, Tracer


def depth_first_search(g: TracedGraph, t: Tracer, source: int) -> list[int]:
    """Return the nodes that can be reached from source, in the order they were discovered."""
    visited = [False] * g.size()
    order = t.list("order", of="g")
    visit(g, t, source, visited, order)
    return order.to_list()


def visit(g: TracedGraph, t: Tracer, u: int, visited: list[bool], order: TracedList) -> None:
    t.enter("visit", node=g.label(u))
    visited[u] = True
    order.append(u)
    g.set_value(u, order.size())
    g.mark_node(u, "active")
    for v in g.neighbors(u):
        if not visited[v]:
            g.mark_edge(u, v, "tree")
            visit(g, t, v, visited, order)
    g.mark_node(u, "visited")
    t.exit()


def run(input: dict, t: Tracer) -> None:
    depth_first_search(t.graph("g", input["graph"]), t, input["source"])
