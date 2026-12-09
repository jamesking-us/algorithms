"""Cycle detection in a directed graph: depth-first search that watches its own path."""

from algoviz import TracedGraph, TracedList, Tracer

UNSEEN, ON_PATH, FINISHED = 0, 1, 2


def find_cycle(g: TracedGraph, t: Tracer) -> list[int]:
    """Return the nodes of one cycle, in the order the edges run, or an empty list if there is none."""
    state = [UNSEEN] * g.size()
    parent = [-1] * g.size()
    cycle = t.list("cycle", of="g")

    for start in range(g.size()):
        if state[start] == UNSEEN and visit(g, t, start, state, parent, cycle):
            break
    if cycle.empty():
        t.note("Every node finished without an edge back to the current path: no cycle")
    return cycle.to_list()


def visit(g: TracedGraph, t: Tracer, u: int, state: list[int], parent: list[int], cycle: TracedList) -> bool:
    """Explore everything reachable from u. Return True as soon as a cycle has been found."""
    t.enter("visit", node=g.label(u))
    state[u] = ON_PATH
    g.mark_node(u, "active")
    found = False
    for v in g.neighbors(u):
        if state[v] == ON_PATH:
            record_cycle(g, u, v, parent, cycle)  # v leads to u, and u -> v closes the loop
            found = True
        elif state[v] == UNSEEN:
            parent[v] = u
            g.mark_edge(u, v, "tree")
            found = visit(g, t, v, state, parent, cycle)
        else:
            g.mark_edge(u, v, "rejected")  # v is finished: nothing beyond it leads back here
        if found:
            break
    if not found:
        state[u] = FINISHED
        g.mark_node(u, "visited")
    t.exit()
    return found


def record_cycle(g: TracedGraph, u: int, v: int, parent: list[int], cycle: TracedList) -> None:
    """The cycle is the path from v down to u, followed by the edge u -> v."""
    nodes = [u]
    while nodes[-1] != v:
        nodes.append(parent[nodes[-1]])
    nodes.reverse()
    for k, node in enumerate(nodes):
        cycle.append(node)
        g.mark_node(node, "path")
        g.mark_edge(node, nodes[(k + 1) % len(nodes)], "path")


def run(input: dict, t: Tracer) -> None:
    find_cycle(t.graph("g", input["graph"]), t)
