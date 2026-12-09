"""Connected components: split an undirected graph into its separate pieces."""

from algoviz import TracedGraph, Tracer


def connected_components(g: TracedGraph, t: Tracer) -> list[int]:
    """Return the component number of each node. Components are numbered from 1 as they are found."""
    component = [0] * g.size()  # 0 means not reached yet
    count = 0
    queue = t.queue("queue", of="g")

    for start in range(g.size()):
        if component[start] != 0:
            continue  # already part of an earlier component
        count += 1
        t.set("components", count)
        component[start] = count
        g.set_value(start, count)
        g.mark_node(start, "frontier")
        queue.push(start)

        while not queue.empty():
            u = queue.pop()
            g.mark_node(u, "active")
            for v in g.neighbors(u):
                if component[v] == 0:
                    component[v] = count
                    g.set_value(v, count)
                    g.mark_edge(u, v, "tree")
                    g.mark_node(v, "frontier")
                    queue.push(v)
            g.mark_node(u, "visited")
    return component


def run(input: dict, t: Tracer) -> None:
    connected_components(t.graph("g", input["graph"]), t)
