"""Topological sort (Kahn's algorithm): order the nodes so that every edge points forward."""

from algoviz import TracedGraph, Tracer


def topological_sort(g: TracedGraph, t: Tracer) -> list[int]:
    """Return every node in an order that respects the edges, or fewer nodes if there is a cycle."""
    indegree = [0] * g.size()
    for _, v, _ in g.edges():
        indegree[v] += 1
    ready = t.queue("ready", of="g")
    order = t.list("order", of="g")

    for u in range(g.size()):
        g.set_value(u, indegree[u])
        if indegree[u] == 0:
            g.mark_node(u, "frontier")
            ready.push(u)

    while not ready.empty():
        u = ready.pop()
        g.mark_node(u, "active")
        order.append(u)
        for v in g.neighbors(u):
            indegree[v] -= 1
            g.set_value(v, indegree[v])
            if indegree[v] == 0:
                g.mark_node(v, "frontier")
                ready.push(v)
        g.mark_node(u, "done")

    if order.size() < g.size():
        for u in range(g.size()):
            if indegree[u] > 0:
                g.mark_node(u, "rejected")
        t.note("The nodes that are left wait on each other in a cycle: no order exists")
    return order.to_list()


def run(input: dict, t: Tracer) -> None:
    topological_sort(t.graph("g", input["graph"]), t)
