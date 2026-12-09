"""Breadth-first search: visit nodes in order of their distance from the source."""

from algoviz import TracedGraph, Tracer


def breadth_first_search(g: TracedGraph, t: Tracer, source: int) -> list[int]:
    """Return the number of edges on a shortest path from source to each node (-1 if none)."""
    dist = [-1] * g.size()
    queue = t.queue("queue", of="g")

    dist[source] = 0
    g.set_value(source, 0)
    g.mark_node(source, "frontier")
    queue.push(source)

    while not queue.empty():
        u = queue.pop()
        g.mark_node(u, "active")
        for v in g.neighbors(u):
            if dist[v] == -1:
                dist[v] = dist[u] + 1
                g.set_value(v, dist[v])
                g.mark_edge(u, v, "tree")
                g.mark_node(v, "frontier")
                queue.push(v)
        g.mark_node(u, "visited")
    return dist


def run(input: dict, t: Tracer) -> None:
    breadth_first_search(t.graph("g", input["graph"]), t, input["source"])


def generate(prng) -> dict:
    """A random input, for cross-language fuzz testing."""
    from algoviz.generate import random_graph

    graph = random_graph(prng)
    return {"graph": graph, "source": prng.next_int(len(graph["nodes"]))}
