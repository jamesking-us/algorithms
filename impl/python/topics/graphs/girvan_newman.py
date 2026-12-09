"""Girvan-Newman: find communities by removing, again and again, the edge that the most shortest paths cross."""

from algoviz import TracedGraph, TracedPlot, Tracer


def edge_betweenness(n: int, ends: list[tuple[int, int]], present: list[bool]) -> list[float]:
    """For every edge still present, the number of shortest paths between pairs of nodes that cross it.

    A pair joined by several shortest paths shares its one unit equally among them. This is Brandes'
    method: one breadth-first search per source, then a pass back from the farthest nodes.
    """
    adjacent: list[list[tuple[int, int]]] = [[] for _ in range(n)]  # (neighbour, edge number)
    for k, (u, v) in enumerate(ends):
        if present[k]:
            adjacent[u].append((v, k))
            adjacent[v].append((u, k))
    score = [0.0] * len(ends)
    for s in range(n):
        distance = [-1] * n
        paths = [0] * n
        before: list[list[tuple[int, int]]] = [[] for _ in range(n)]
        order = []
        distance[s] = 0
        paths[s] = 1
        queue = [s]
        head = 0
        while head < len(queue):
            v = queue[head]
            head += 1
            order.append(v)
            for w, k in adjacent[v]:
                if distance[w] < 0:
                    distance[w] = distance[v] + 1
                    queue.append(w)
                if distance[w] == distance[v] + 1:
                    paths[w] += paths[v]
                    before[w].append((v, k))
        dependency = [0.0] * n
        for w in reversed(order):
            for v, k in before[w]:
                share = paths[v] / paths[w] * (1.0 + dependency[w])
                score[k] += share
                dependency[v] += share
    for k in range(len(ends)):
        score[k] /= 2  # every pair was counted from both ends
    return score


def communities(n: int, ends: list[tuple[int, int]], present: list[bool]) -> list[int]:
    """Number the connected components 0, 1, 2, ... in order of their smallest node."""
    adjacent: list[list[int]] = [[] for _ in range(n)]
    for k, (u, v) in enumerate(ends):
        if present[k]:
            adjacent[u].append(v)
            adjacent[v].append(u)
    group = [-1] * n
    count = 0
    for s in range(n):
        if group[s] != -1:
            continue
        group[s] = count
        queue = [s]
        head = 0
        while head < len(queue):
            v = queue[head]
            head += 1
            for w in adjacent[v]:
                if group[w] == -1:
                    group[w] = count
                    queue.append(w)
        count += 1
    return group


def modularity(n: int, ends: list[tuple[int, int]], group: list[int]) -> float:
    """How much more the communities hold of the original edges than random wiring with the same degrees would.

    Q = sum over communities c of L_c / m - (d_c / 2m)^2, where L_c counts the edges inside c and d_c adds up
    the degrees of its nodes. Worked in whole numbers as (4m sum L_c - sum d_c^2) / 4m^2.
    """
    m = len(ends)
    if m == 0:
        return 0.0
    inside = [0] * n
    degree = [0] * n
    for u, v in ends:
        degree[group[u]] += 1
        degree[group[v]] += 1
        if group[u] == group[v]:
            inside[group[u]] += 1
    numerator = 0
    for c in range(n):
        numerator += 4 * m * inside[c] - degree[c] * degree[c]
    return numerator / (4 * m * m)


def show(g: TracedGraph, t: Tracer, shown: list[int], group: list[int]) -> None:
    """Write each node's community number beside it, where it changed."""
    for x in range(g.size()):
        if shown[x] != group[x]:
            shown[x] = group[x]
            g.set_value(x, group[x])
    t.set("communities", max(group) + 1)


def girvan_newman(g: TracedGraph, chart: TracedPlot, t: Tracer) -> tuple[list[int], float]:
    """Remove every edge in turn and return the split into communities with the highest modularity, and that modularity."""
    n = g.size()
    ends = [(u, v) for u, v, _ in g.edges()]
    present = [True] * len(ends)
    shown = [-1] * n
    group = communities(n, ends, present)
    show(g, t, shown, group)
    q = modularity(n, ends, group)
    t.set("modularity", q)
    chart.add("modularity", 0, q)
    best = q
    best_group = list(group)

    for step in range(1, len(ends) + 1):
        score = edge_betweenness(n, ends, present)
        cut = -1
        for k in range(len(ends)):
            if present[k]:
                u, v = ends[k]
                if score[k] != g.weight(u, v):
                    g.set_weight(u, v, score[k])
                if cut == -1 or score[k] > score[cut] + 1e-9:
                    cut = k  # the first edge with the highest score
        u, v = ends[cut]
        g.mark_edge(u, v, "active")
        present[cut] = False
        g.mark_edge(u, v, "rejected")

        split = communities(n, ends, present)
        if split != group:
            group = split
            show(g, t, shown, group)
            q = modularity(n, ends, group)
            t.set("modularity", q)
            if q > best + 1e-9:
                best = q
                best_group = list(group)
        chart.add("modularity", step, q)

    t.note("The split with the highest modularity is the answer")
    show(g, t, shown, best_group)
    t.set("modularity", best)
    for u, v in ends:
        g.mark_edge(u, v, "done" if best_group[u] == best_group[v] else "rejected")
    return best_group, best


def run(input: dict, t: Tracer) -> None:
    t.legend("active", "Most crossed")
    t.legend("rejected", "Removed")
    t.legend("done", "Inside a community")
    g = t.graph("g", input["graph"])
    chart = t.plot("modularity", ["modularity"], "edges removed", "modularity")
    girvan_newman(g, chart, t)
