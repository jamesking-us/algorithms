"""Karger's randomised minimum cut: contract random edges until two groups of nodes remain, and keep the
lightest cut found over many independent runs."""

from algoviz import Prng, TracedGraph, Tracer


def cut_weight(edges: list[tuple[int, int, float]], side: list[bool]) -> int:
    """The total weight of the edges with one end on each side."""
    return sum(int(w) for u, v, w in edges if side[u] != side[v])


def true_minimum(g: TracedGraph) -> int:
    """The lightest cut, by trying every way to split the nodes in two (node 0 stays on the first side)."""
    n = g.size()
    best = -1
    for mask in range(1, 1 << (n - 1)):
        side = [u > 0 and (mask >> (u - 1)) & 1 == 1 for u in range(n)]
        weight = cut_weight(g.edges(), side)
        if best == -1 or weight < best:
            best = weight
    return best


def contract(g: TracedGraph, prng: Prng, t: Tracer) -> list[int]:
    """One run: while more than two groups remain, pick an edge between two groups at random, with probability
    in proportion to its weight, and merge its groups. Returns the group of each node at the end."""
    edges = g.edges()
    n = g.size()
    group = list(range(n))  # every node starts as a group of its own
    inside = [False] * len(edges)  # whether the edge now joins two nodes of one group
    groups = n
    while groups > 2:
        total = 0
        for u, v, w in edges:
            if group[u] != group[v]:
                total += int(w)
        if total == 0:
            break  # the graph is not connected: the groups left are already cut apart by nothing
        pick = prng.next_int(total)  # a point along the crossing edges laid end to end
        chosen = -1
        for k, (u, v, w) in enumerate(edges):
            if group[u] != group[v]:
                if pick < int(w):
                    chosen = k
                    break
                pick -= int(w)
        u, v, _ = edges[chosen]
        keep, gone = group[u], group[v]
        g.mark_edge(u, v, "tree")
        inside[chosen] = True
        for x in range(n):
            if group[x] == gone:
                group[x] = keep
        groups -= 1
        t.set("groups", groups)
        for k, (a, b, _) in enumerate(edges):
            if not inside[k] and group[a] == group[b]:
                inside[k] = True
                g.mark_edge(a, b, "rejected")  # a loop on the merged group: it can never be cut
    return group


def show_cut(g: TracedGraph, group: list[int]) -> None:
    """Colour the two groups and the edges between them."""
    for u in range(g.size()):
        g.mark_node(u, "active" if group[u] == group[0] else "done")
    for u, v, _ in g.edges():
        if group[u] != group[v]:
            g.mark_edge(u, v, "target")


def clear(g: TracedGraph) -> None:
    for u in range(g.size()):
        g.mark_node(u, "idle")
    for u, v, _ in g.edges():
        g.mark_edge(u, v, "idle")


def karger(g: TracedGraph, runs: int, shown: int, prng: Prng, t: Tracer) -> int:
    """Return the lightest cut found in `runs` runs. The first `shown` runs are traced step by step."""
    n = g.size()
    minimum = true_minimum(g)
    chart = t.plot("cuts", ["cut found", "best so far"], "run", "cut weight", steps=["best so far"])
    chart.reference("minimum cut", minimum)
    best = -1
    best_group: list[int] = []
    hits = 0
    for run in range(1, runs + 1):
        quiet = run > shown
        if run == shown + 1:
            t.note(f"Skipping ahead: the other {runs - shown} runs are shown only on the chart")
        if quiet:
            t.pause()
        t.set("run", run)
        if run > 1:
            clear(g)
        group = contract(g, prng, t)
        side = [group[u] == group[0] for u in range(n)]
        cut = cut_weight(g.edges(), side)
        show_cut(g, group)
        t.resume()
        if not quiet:
            t.note(f"Run {run}: two groups remain, and the edges between them weigh {cut}")
        if cut == minimum:
            hits += 1
        if best == -1 or cut < best:
            best = cut
            best_group = group
        chart.add("cut found", run, cut)
        chart.add("best so far", run, best)
    if runs > shown:
        clear(g)
        show_cut(g, best_group)
    t.set("best cut", best)
    t.set("runs that found the minimum", hits)
    pairs = n * (n - 1) // 2
    t.note(f"{hits} of {runs} runs found a cut of weight {minimum}, the minimum. For {n} nodes the theory promises "
           f"at least 1 run in {pairs}: {pairs} runs all miss with probability below 1/e, and {pairs} times ln n runs "
           f"below 1/n")
    return best


def run(input: dict, t: Tracer) -> None:
    t.legend("tree", "Contracted")
    t.legend("rejected", "Inside a group")
    t.legend("target", "Cut edge")
    t.legend("active", "Side of the first node")
    t.legend("done", "Other side")
    g = t.graph("g", input["graph"])
    karger(g, input["runs"], input["shown"], Prng(input["seed"]), t)
