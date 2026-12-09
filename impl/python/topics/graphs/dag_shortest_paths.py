"""Shortest paths in a DAG: put the nodes in topological order, then relax every edge once, in that order."""

from algoviz import TracedGraph, Tracer

INFINITY = float("inf")


def topological_order(g: TracedGraph, t: Tracer) -> list[int]:
    """Kahn's algorithm: return the nodes in an order where every edge points forward."""
    indegree = [0] * g.size()
    for _, v, _ in g.edges():
        indegree[v] += 1
    ready = t.queue("ready", of="g")
    order = t.list("order", of="g")
    for u in range(g.size()):
        if indegree[u] == 0:
            ready.push(u)
    while not ready.empty():
        u = ready.pop()
        order.append(u)
        g.mark_node(u, "visited")
        for v in g.neighbors(u):
            indegree[v] -= 1
            if indegree[v] == 0:
                ready.push(v)
    return order.to_list()


def dag_shortest_paths(g: TracedGraph, t: Tracer, source: int, longest: bool = False) -> list[float]:
    """Return the cost of the cheapest route from source to each node (infinity if none).

    With `longest`, return the cost of the dearest route instead (minus infinity if none).
    Edge weights may be negative; the graph must have no cycle.
    """
    order = topological_order(g, t)
    if longest:
        t.note("Every edge points forward in this order. One pass keeps the larger candidate at each node: the longest routes")
    else:
        t.note("Every edge points forward in this order, so one pass relaxes each edge after its tail is final")
    unreached = -INFINITY if longest else INFINITY
    dist = [unreached] * g.size()
    parent = [-1] * g.size()
    dist[source] = 0
    g.set_value(source, 0)

    for u in order:
        if dist[u] == unreached:
            g.mark_node(u, "rejected")  # no route from the source reaches u
            continue
        g.mark_node(u, "active")
        for v in g.neighbors(u):
            candidate = dist[u] + g.weight(u, v)
            better = candidate > dist[v] if longest else candidate < dist[v]
            if better:
                if parent[v] != -1:
                    g.mark_edge(parent[v], v, "idle")
                dist[v] = candidate
                parent[v] = u
                g.set_value(v, candidate)
                g.mark_edge(u, v, "tree")
        g.mark_node(u, "done")
    return dist


def run(input: dict, t: Tracer) -> None:
    dag_shortest_paths(t.graph("g", input["graph"]), t, input["source"], input["longest"])
