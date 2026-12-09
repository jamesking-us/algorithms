"""Graph representations: one edge list stored as an adjacency matrix and as adjacency lists."""

from algoviz import TracedBuckets, TracedGraph, TracedGrid, Tracer


def build_matrix(g: TracedGraph, t: Tracer) -> TracedGrid:
    """One row and one column per node: matrix[u][v] is 1 when there is an edge from u to v."""
    n = g.size()
    labels = [g.label(u) for u in range(n)]
    matrix = t.table("matrix", labels, labels)
    for u in range(n):
        for v in range(n):
            matrix.set(u, v, 0)  # every pair of nodes gets a cell, edge or no edge
    return matrix


def build_lists(g: TracedGraph, t: Tracer) -> TracedBuckets:
    """One list per node, empty to begin with: lists[u] will hold the neighbours of u."""
    return t.buckets("lists", g.size())


def add_edge(matrix: TracedGrid, lists: TracedBuckets, u: int, v: int, directed: bool) -> None:
    """Record the edge from u to v in both structures. An undirected edge is recorded both ways."""
    matrix.set(u, v, 1)
    lists.put(u, v)
    if not directed:
        matrix.set(v, u, 1)
        lists.put(v, u)


def matrix_has_edge(matrix: TracedGrid, u: int, v: int) -> bool:
    """Is there an edge from u to v? One cell answers it."""
    return matrix.get(u, v) == 1


def list_position(lists: TracedBuckets, u: int, v: int) -> int:
    """Where v is in the list of u, or -1 if there is no edge from u to v. Scans the list."""
    lists.probe(u)
    for i in range(lists.size(u)):
        if lists.key(u, i) == v:
            return i
    return -1


def matrix_neighbours(matrix: TracedGrid, u: int) -> list[int]:
    """The neighbours of u: every column of row u has to be read."""
    return [v for v in range(matrix.cols()) if matrix.get(u, v) == 1]


def list_neighbours(lists: TracedBuckets, u: int) -> list[int]:
    """The neighbours of u: its list is the answer."""
    lists.probe(u)
    return [lists.key(u, i) for i in range(lists.size(u))]


def names(g: TracedGraph, nodes: list[int]) -> str:
    """The labels of some nodes as one piece of text, for display."""
    return " ".join(g.label(v) for v in nodes) if nodes else "none"


def ask_edge(g: TracedGraph, matrix: TracedGrid, lists: TracedBuckets, t: Tracer, u: int, v: int) -> bool:
    """Answer "is there an edge from u to v?" with each structure and show what each one read."""
    t.set("question", f"edge {g.label(u)} to {g.label(v)}?")
    g.mark_node(u, "active")
    g.mark_node(v, "target")
    found = matrix_has_edge(matrix, u, v)
    t.set("matrix cells read", 1)
    position = list_position(lists, u, v)
    t.set("list entries read", position + 1 if position != -1 else lists.size(u))
    t.set("answer", "yes" if found else "no")
    g.mark_node(u, "idle")
    g.mark_node(v, "idle")
    return found


def ask_neighbours(g: TracedGraph, matrix: TracedGrid, lists: TracedBuckets, t: Tracer, u: int) -> list[int]:
    """Answer "who are the neighbours of u?" with each structure and show what each one read."""
    t.set("question", f"neighbours of {g.label(u)}?")
    g.mark_node(u, "active")
    from_matrix = matrix_neighbours(matrix, u)
    t.set("matrix cells read", matrix.cols())
    from_lists = list_neighbours(lists, u)
    t.set("list entries read", len(from_lists))
    for v in from_lists:
        g.mark_node(v, "frontier")
    t.set("answer", names(g, from_lists))
    for v in from_lists:
        g.mark_node(v, "idle")
    g.mark_node(u, "idle")
    return from_matrix


def run(input: dict, t: Tracer) -> None:
    g = t.graph("g", input["graph"])
    matrix = build_matrix(g, t)
    lists = build_lists(g, t)
    for u, v, _ in g.edges():
        g.mark_edge(u, v, "done")
        add_edge(matrix, lists, u, v, g.directed)
    for u, v in input["edge_queries"]:
        ask_edge(g, matrix, lists, t, u, v)
    for u in input["neighbour_queries"]:
        ask_neighbours(g, matrix, lists, t, u)
