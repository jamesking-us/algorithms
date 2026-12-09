"""Tree diameter: the longest path in a tree, found with two searches. The node farthest from anywhere is one end of it."""

from algoviz import TracedGraph, TracedQueue, Tracer


def farthest(g: TracedGraph, queue: TracedQueue, start: int) -> tuple[int, list[int], list[int]]:
    """Breadth-first search of the tree from start, adding up edge weights along the way.

    Returns the farthest node (the first in node order if several tie), every node's distance and
    every node's parent on its path from start. In a tree each node has exactly one such path, so
    the first distance found for a node is its only one.
    """
    n = g.size()
    distance = [-1] * n
    parent = [-1] * n
    distance[start] = 0
    g.set_value(start, 0)
    g.mark_node(start, "pivot")
    queue.push(start)
    while not queue.empty():
        u = queue.pop()
        if u != start:
            g.mark_node(u, "visited")
        for v in g.neighbors(u):
            if distance[v] == -1:
                distance[v] = distance[u] + g.weight(u, v)
                parent[v] = u
                g.set_value(v, distance[v])
                g.mark_edge(u, v, "tree")
                g.mark_node(v, "frontier")
                queue.push(v)
    far = start
    for v in range(n):
        if distance[v] > distance[far]:
            far = v
    g.mark_node(far, "target")
    return far, distance, parent


def tree_diameter(g: TracedGraph, t: Tracer, start: int) -> tuple[int, list[int]]:
    """Return the length of the longest path in the tree and the path itself, as a list of nodes."""
    queue = t.queue("queue", of="g")
    end, _, parent = farthest(g, queue, start)
    t.note(f"{g.label(end)} is farthest from {g.label(start)}, so it is one end of a longest path. Search again from {g.label(end)}")
    for v in range(g.size()):
        g.set_value(v, None)
        if v != end:
            g.mark_node(v, "idle")
        if parent[v] != -1:
            g.mark_edge(parent[v], v, "idle")

    other, distance, parent = farthest(g, queue, end)
    path = [other]
    g.mark_node(other, "path")
    while path[-1] != end:
        v = path[-1]
        g.mark_edge(parent[v], v, "path")
        g.mark_node(parent[v], "path")
        path.append(parent[v])
    t.set("diameter", distance[other])
    return distance[other], path


def run(input: dict, t: Tracer) -> None:
    t.legend("pivot", "Start")
    t.legend("target", "Farthest")
    tree_diameter(t.graph("g", input["graph"]), t, input["start"])
