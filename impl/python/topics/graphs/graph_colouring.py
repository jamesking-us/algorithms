"""Graph colouring: give each node the smallest colour no neighbour has, and see how much the order matters."""

from algoviz import TracedGraph, Tracer


def greedy_colouring(g: TracedGraph, t: Tracer, order: list[int], name: str) -> list[int]:
    """Colour the nodes one at a time in the given order. Colours are numbered from 1.

    Returns the colour of each node. `name` labels the order on screen.
    """
    colour = [0] * g.size()  # 0: not coloured yet
    used = 0
    # taken_by[c] == u means a neighbour of u has colour c. One list serves every node without being cleared.
    taken_by = [-1] * (g.size() + 2)
    coloured = t.list(name, of="g")
    for u in order:
        g.mark_node(u, "active")
        for v in g.neighbors(u):
            taken_by[colour[v]] = u
        c = 1
        while taken_by[c] == u:
            c += 1
        colour[u] = c
        g.set_value(u, c)
        g.mark_node(u, "done")
        coloured.append(u)
        if c > used:
            used = c
            t.set(f"colours, {name}", used)
    return colour


def largest_degree_first(g: TracedGraph) -> list[int]:
    """The nodes sorted by how many neighbours they have, most first. Ties keep their numbering."""
    degree = [0] * g.size()
    for u, v, _ in g.edges():
        degree[u] += 1
        degree[v] += 1
    return sorted(range(g.size()), key=lambda u: -degree[u])


def run(input: dict, t: Tracer) -> None:
    g = t.graph("g", input["graph"])
    greedy_colouring(g, t, input["order"], "given order")

    t.note("The same graph again, this time colouring the nodes with the most neighbours first")
    for u in range(g.size()):
        g.set_value(u, None)
        g.mark_node(u, "idle")
    greedy_colouring(g, t, largest_degree_first(g), "degree order")
