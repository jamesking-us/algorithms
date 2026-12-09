"""Strongly connected components (Kosaraju's algorithm): two depth-first passes."""

from algoviz import TracedGraph, TracedStack, Tracer


def strongly_connected_components(g: TracedGraph, t: Tracer) -> list[int]:
    """Return the component number of each node. Components are numbered from 1 as they are found."""
    incoming: list[list[int]] = [[] for _ in range(g.size())]  # the graph with every edge reversed
    for u, v, _ in g.edges():
        incoming[v].append(u)
    finished = t.stack("finished", of="g")

    t.set("pass", 1)
    visited = [False] * g.size()
    for start in range(g.size()):
        if not visited[start]:
            explore(g, t, start, visited, finished)

    t.set("pass", 2)
    component = [0] * g.size()  # 0 means not assigned yet
    count = 0
    while not finished.empty():
        root = finished.pop()
        if component[root] == 0:
            count += 1
            t.set("components", count)
            collect(g, t, root, count, incoming, component)
    return component


def explore(g: TracedGraph, t: Tracer, u: int, visited: list[bool], finished: TracedStack) -> None:
    """First pass: ordinary depth-first search that stacks each node at the moment it finishes."""
    t.enter("explore", node=g.label(u))
    visited[u] = True
    g.mark_node(u, "active")
    for v in g.neighbors(u):
        if not visited[v]:
            explore(g, t, v, visited, finished)
    g.mark_node(u, "visited")
    finished.push(u)
    t.exit()


def collect(
    g: TracedGraph, t: Tracer, u: int, number: int, incoming: list[list[int]], component: list[int]
) -> None:
    """Second pass: walk edges backwards from u, gathering every unassigned node that can reach it."""
    t.enter("collect", node=g.label(u))
    component[u] = number
    g.set_value(u, number)
    g.mark_node(u, "done")
    for p in incoming[u]:
        g.inspect(p, u)
        if component[p] == 0:
            g.mark_edge(p, u, "tree")
            collect(g, t, p, number, incoming, component)
        elif component[p] != number:
            g.mark_edge(p, u, "rejected")  # p is in an earlier component: this edge runs between two
    t.exit()


def run(input: dict, t: Tracer) -> None:
    strongly_connected_components(t.graph("g", input["graph"]), t)
