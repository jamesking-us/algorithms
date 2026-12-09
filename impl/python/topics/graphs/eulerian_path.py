"""Eulerian path: Hierholzer's algorithm walks until it is stuck, then backs up to pick up the edges it missed."""

from algoviz import TracedGraph, Tracer


def eulerian_trail(g: TracedGraph, t: Tracer) -> list[int]:
    """Return the nodes of a walk that uses every edge exactly once, or [] if there is no such walk."""
    n = g.size()
    ends = [(u, v) for u, v, _ in g.edges()]
    touching: list[list[int]] = [[] for _ in range(n)]  # the edges at each node
    for k, (u, v) in enumerate(ends):
        touching[u].append(k)
        touching[v].append(k)

    # A walk enters and leaves a node in pairs of edges, so only its two ends may have an odd number.
    unused = [len(touching[u]) for u in range(n)]  # edges at each node that the walk has not used yet
    for u in range(n):
        g.set_value(u, unused[u])
    odd = [u for u in range(n) if unused[u] % 2 == 1]
    for u in odd:
        g.mark_node(u, "target")
    t.set("odd nodes", len(odd))
    if len(odd) > 2:
        t.note(
            f"{len(odd)} nodes have an odd number of edges. A walk uses up the edges of every node "
            "it passes through two at a time, so only its two ends can be odd: no walk uses every edge once"
        )
        return []
    if len(odd) == 2:
        t.note(f"Two nodes are odd, so the walk must start at one and end at the other. Start at {g.label(odd[0])}")
        start = odd[0]
    else:
        t.note("No node is odd, so the walk can start anywhere and will end where it started")
        start = 0
        while start < n - 1 and unused[start] == 0:
            start += 1

    used = [False] * len(ends)
    looked = [0] * n  # how many of each node's edges the walk has already looked at
    stack = t.stack("stack", of="g")
    trail = t.list("trail", of="g")
    stack.push(start)
    g.mark_node(start, "active")
    while not stack.empty():
        u = stack.top()
        while looked[u] < len(touching[u]) and used[touching[u][looked[u]]]:
            looked[u] += 1
        if looked[u] < len(touching[u]):
            # Walk on along an unused edge.
            k = touching[u][looked[u]]
            v = ends[k][1] if ends[k][0] == u else ends[k][0]
            used[k] = True
            g.mark_edge(u, v, "tree")
            unused[u] -= 1
            g.set_value(u, unused[u])
            unused[v] -= 1
            g.set_value(v, unused[v])
            g.mark_node(u, "frontier")
            stack.push(v)
            g.mark_node(v, "active")
        else:
            # Stuck: every edge here is used, so this node's place in the trail is settled.
            stack.pop()
            g.mark_node(u, "done")
            if not trail.empty():
                g.mark_edge(trail.get(trail.size() - 1), u, "path")
            trail.append(u)

    if trail.size() != len(ends) + 1:
        t.note("The walk is over but some edges were never reached: the graph is in separate pieces, so no walk uses them all")
        return []
    return trail.to_list()


def run(input: dict, t: Tracer) -> None:
    eulerian_trail(t.graph("g", input["graph"]), t)
