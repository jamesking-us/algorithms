"""Deadlock detection: when every resource has a single instance, the processes are deadlocked
exactly when the wait-for graph has a cycle. Build that graph from the resource-allocation graph,
then search it depth first for a cycle."""

from algoviz import TracedGraph, TracedList, Tracer

UNSEEN, ON_PATH, FINISHED = 0, 1, 2


def wait_for_edges(rag: TracedGraph, processes: int) -> tuple[list[list[int]], list[int]]:
    """In the resource-allocation graph an edge P -> R is a request and R -> Q an assignment.
    P waits for Q when it requests a resource that Q holds. Return the wait-for edges and, for
    each, the resource it goes through."""
    edges: list[list[int]] = []
    via: list[int] = []
    for p in range(processes):
        for r in rag.neighbors(p):  # p requests r
            for q in rag.neighbors(r):  # r is held by q
                if [p, q] not in edges:
                    edges.append([p, q])
                    via.append(r)
    return edges, via


def find_deadlock(g: TracedGraph, t: Tracer) -> list[int]:
    """Return the processes on one cycle of the wait-for graph, in the order they wait for one
    another, or an empty list if there is no cycle."""
    state = [UNSEEN] * g.size()
    parent = [-1] * g.size()
    cycle = t.list("deadlocked", of="wait-for")
    for start in range(g.size()):
        if state[start] == UNSEEN and visit(g, t, start, state, parent, cycle):
            break
    return cycle.to_list()


def visit(g: TracedGraph, t: Tracer, u: int, state: list[int], parent: list[int], cycle: TracedList) -> bool:
    """Follow everything u waits for. Return True as soon as a cycle has been found."""
    t.enter("visit", process=g.label(u))
    state[u] = ON_PATH
    g.mark_node(u, "active")
    found = False
    for v in g.neighbors(u):
        if state[v] == ON_PATH:
            record_cycle(g, u, v, parent, cycle)  # v waits, through the path, for u, and u waits for v
            found = True
        elif state[v] == UNSEEN:
            parent[v] = u
            g.mark_edge(u, v, "tree")
            found = visit(g, t, v, state, parent, cycle)
        else:
            g.mark_edge(u, v, "rejected")  # v is finished: nothing it waits for leads back here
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


def detect(graph: dict, processes: int, t: Tracer) -> list[int]:
    """Detect a deadlock among the first `processes` nodes of the resource-allocation graph."""
    rag = t.graph("resources", graph)
    edges, via = wait_for_edges(rag, processes)
    wait_for = t.graph("wait-for", {"directed": True, "nodes": graph["nodes"][:processes], "edges": edges})
    cycle = find_deadlock(wait_for, t)
    if not cycle:
        t.note("Every process finished without waiting, through others, for itself: no deadlock")
        return cycle
    names = ", ".join(wait_for.label(p) for p in cycle)
    t.note(f"{names} wait for one another in a circle: they are deadlocked")
    for k, p in enumerate(cycle):
        q = cycle[(k + 1) % len(cycle)]
        r = via[edges.index([p, q])]
        rag.mark_node(p, "path")
        rag.mark_node(r, "path")
        rag.mark_edge(p, r, "path")
        rag.mark_edge(r, q, "path")
    return cycle


def run(input: dict, t: Tracer) -> None:
    t.legend("path", "Deadlocked")
    detect(input["graph"], input["processes"], t)
