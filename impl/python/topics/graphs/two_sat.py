"""2-SAT: decide whether clauses of two literals can all hold at once, from the strongly connected components of the implication graph."""

from algoviz import TracedGraph, TracedStack, Tracer


def node(literal: int) -> int:
    """Literal +i (variable i is true) is node 2(i - 1); literal -i (it is false) is the node after it."""
    return 2 * (abs(literal) - 1) + (1 if literal < 0 else 0)


def implications(clauses: list[list[int]]) -> list[list[int]]:
    """The edges of the implication graph: a clause (a or b) means "not a implies b" and "not b implies a"."""
    edges = []
    for a, b in clauses:
        edges.append([node(-a), node(b)])
        if a != b:
            edges.append([node(-b), node(a)])
    return edges


def satisfy(g: TracedGraph, t: Tracer) -> list[bool] | None:
    """Return a value for each variable that makes every clause true, or None if there is none.

    Node 2i of g is variable i, node 2i + 1 its negation, and every edge is an implication.
    """
    component = strongly_connected_components(g, t)
    values = []
    for i in range(g.size() // 2):
        x, not_x = 2 * i, 2 * i + 1
        if component[x] == component[not_x]:
            g.mark_node(x, "rejected")
            g.mark_node(not_x, "rejected")
            t.note(
                f"{g.label(x)} and {g.label(not_x)} are in one component, so each implies the other: no values work"
            )
            return None
        # Components are numbered in topological order. Make true the literal whose component comes later:
        # nothing it leads to can lead back to its negation.
        value = component[x] > component[not_x]
        g.mark_node(x if value else not_x, "path")
        g.mark_node(not_x if value else x, "rejected")
        t.set(g.label(x), "true" if value else "false")
        values.append(value)
    return values


def strongly_connected_components(g: TracedGraph, t: Tracer) -> list[int]:
    """Kosaraju's algorithm. Returns each node's component, numbered from 1 in topological order."""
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
    """First pass: depth-first search that stacks each node at the moment it finishes."""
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
    t.exit()


def formula(literals: list[dict], clauses: list[list[int]]) -> str:
    """The clauses written out, such as "(x1 ∨ ¬x2) ∧ (x2 ∨ x3)"."""
    return " ∧ ".join(f"({literals[node(a)]['label']} ∨ {literals[node(b)]['label']})" for a, b in clauses)


def run(input: dict, t: Tracer) -> None:
    literals, clauses = input["literals"], input["clauses"]
    t.set("formula", formula(literals, clauses))
    g = t.graph("g", {"directed": True, "nodes": literals, "edges": implications(clauses)})
    satisfy(g, t)
