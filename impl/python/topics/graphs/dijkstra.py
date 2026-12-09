"""Dijkstra's algorithm: cheapest routes from one source when no edge weight is negative."""

from algoviz import TracedGraph, Tracer

INFINITY = float("inf")


def dijkstra(g: TracedGraph, t: Tracer, source: int) -> list[float]:
    """Return the cost of the cheapest route from source to each node (infinity if none)."""
    dist = [INFINITY] * g.size()
    parent = [-1] * g.size()
    done = [False] * g.size()
    frontier = t.priority_queue("frontier", of="g")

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
            candidate = dist[u] + g.weight(u, v)
            if candidate < dist[v]:
                if parent[v] != -1:
                    g.mark_edge(parent[v], v, "idle")
                dist[v] = candidate
                parent[v] = u
                g.set_value(v, candidate)
                g.mark_edge(u, v, "tree")
                g.mark_node(v, "frontier")
                frontier.push(v, candidate)
        g.mark_node(u, "done")
    return dist


def run(input: dict, t: Tracer) -> None:
    dijkstra(t.graph("g", input["graph"]), t, input["source"])
