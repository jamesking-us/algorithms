"""k-core decomposition: peel away every node with fewer than k neighbours left, for k = 1, 2, 3, ...; what survives is the k-core."""

from algoviz import TracedGraph, TracedGrid, Tracer


def core_numbers(g: TracedGraph, cores: TracedGrid, t: Tracer) -> list[int]:
    """Return the core number of every node: the largest k for which it belongs to the k-core.

    The k-core is what is left of an undirected graph after nodes with fewer than k neighbours
    are removed, again and again, until none is left.
    """
    n = g.size()
    degree = [0] * n
    for u, v, _ in g.edges():
        degree[u] += 1
        degree[v] += 1
    for u in range(n):
        g.set_value(u, degree[u])
    removed = [False] * n
    core = [0] * n
    peel = t.queue("peel", of="g")
    remaining = n
    k = 0
    while remaining > 0:
        k += 1
        t.set("k", k)
        queued = [False] * n
        for u in range(n):
            if not removed[u] and degree[u] < k:
                queued[u] = True
                g.mark_node(u, "frontier")
                peel.push(u)
        while not peel.empty():
            u = peel.pop()
            removed[u] = True
            remaining -= 1
            core[u] = k - 1  # u survived into the (k-1)-core but not into the k-core
            cores.set(0, u, core[u])
            g.set_value(u, None)
            g.mark_node(u, "visited")
            for v in g.neighbors(u):
                if not removed[v]:
                    g.mark_edge(u, v, "rejected")
                    degree[v] -= 1
                    g.set_value(v, degree[v])
                    if degree[v] < k and not queued[v]:
                        queued[v] = True
                        g.mark_node(v, "frontier")
                        peel.push(v)

    innermost = 0
    for u in range(n):
        innermost = max(innermost, core[u])
    t.note(f"The innermost core is the {innermost}-core: every node in it has at least {innermost} neighbours in it")
    for u in range(n):
        if core[u] == innermost:
            g.mark_node(u, "target")
    for u, v, _ in g.edges():
        if core[u] == innermost and core[v] == innermost:
            g.mark_edge(u, v, "target")
    return core


def run(input: dict, t: Tracer) -> None:
    t.legend("frontier", "To peel")
    t.legend("visited", "Peeled")
    t.legend("rejected", "Removed")
    t.legend("target", "Innermost core")
    g = t.graph("g", input["graph"])
    cores = t.table("cores", ["core"], [g.label(u) for u in range(g.size())])
    core_numbers(g, cores, t)
