"""Stoer-Wagner minimum cut: order the nodes by how tightly each joins the ones before it, then merge the last two."""

from algoviz import TracedGraph, Tracer


class Contraction:
    """An undirected weighted graph whose nodes can be merged.

    Each surviving node stands for a group of the original nodes. `weight[a][b]` is the total
    weight of the edges between groups a and b, and one of those edges, `carrier[a][b]`, is shown
    with that total; any others between the two groups are ruled out.
    """

    def __init__(self, g: TracedGraph) -> None:
        self.g = g
        n = g.size()
        self.tail = [u for u, _, _ in g.edges()]
        self.head = [v for _, v, _ in g.edges()]
        self.original = [int(w) for _, _, w in g.edges()]
        self.weight = [[0] * n for _ in range(n)]
        self.carrier = [[-1] * n for _ in range(n)]  # an edge between the two groups, or -1
        for k in range(len(self.original)):
            u, v = self.tail[k], self.head[k]
            self.weight[u][v] += self.original[k]
            self.weight[v][u] += self.original[k]
            self.carrier[u][v] = k
            self.carrier[v][u] = k
        self.members = [[u] for u in range(n)]
        self.alive = [True] * n
        self.shown = [False] * n  # whether the node has a number beside it
        self.absorbed = [False] * len(self.original)  # whether the edge is ruled out

    def connect(self, a: int, b: int, weight: int) -> None:
        """Groups a and b are joined by this total weight: show it on the edge that carries it."""
        self.weight[a][b] = weight
        self.weight[b][a] = weight
        k = self.carrier[a][b]
        self.g.set_weight(self.tail[k], self.head[k], weight)

    def merge(self, keep: int, gone: int) -> None:
        """Fold group `gone` into group `keep`: every edge out of `gone` now leaves `keep`."""
        k = self.carrier[keep][gone]
        if k != -1:
            self.absorbed[k] = True
            self.g.mark_edge(self.tail[k], self.head[k], "rejected")  # inside one group now: no cut can use it
        for x in range(self.g.size()):
            if self.alive[x] and x != keep and x != gone and self.weight[gone][x] > 0:
                if self.carrier[keep][x] == -1:
                    self.carrier[keep][x] = self.carrier[gone][x]  # the edge out of `gone` carries on as it is
                    self.carrier[x][keep] = self.carrier[gone][x]
                    self.weight[keep][x] = self.weight[gone][x]
                    self.weight[x][keep] = self.weight[gone][x]
                else:
                    self.connect(keep, x, self.weight[keep][x] + self.weight[gone][x])
                    k = self.carrier[gone][x]
                    self.absorbed[k] = True
                    self.g.mark_edge(self.tail[k], self.head[k], "rejected")  # its weight now counts on the other edge
        self.alive[gone] = False
        self.members[keep] += self.members[gone]
        self.g.mark_node(gone, "rejected")


def names(g: TracedGraph, group: list[int]) -> str:
    labels = [g.label(u) for u in sorted(group)]
    return labels[0] if len(labels) == 1 else ", ".join(labels[:-1]) + " and " + labels[-1]


def phase(net: Contraction) -> tuple[int, int, int]:
    """Add the groups one at a time, always the one joined most heavily to those already added.

    Returns the last two added and the weight joining the last one to all the others: the cut of the phase.
    """
    g = net.g
    n = g.size()
    added = [False] * n
    joined = [0] * n  # the weight joining each group to the groups added so far
    remaining = sum(1 for u in range(n) if net.alive[u])
    current = next(u for u in range(n) if net.alive[u])
    before = -1
    while True:
        added[current] = True
        remaining -= 1
        g.mark_node(current, "visited")
        if remaining == 0:
            break
        for x in range(n):
            if net.alive[x] and not added[x] and net.weight[current][x] > 0:
                k = net.carrier[current][x]
                g.inspect(net.tail[k], net.head[k])
                joined[x] += net.weight[current][x]
                g.set_value(x, joined[x])
                net.shown[x] = True
        best = -1
        for x in range(n):
            if net.alive[x] and not added[x] and (best == -1 or joined[x] > joined[best]):
                best = x
        before = current
        current = best
    g.mark_node(before, "pivot")
    g.mark_node(current, "target")
    return before, current, joined[current]


def min_cut(g: TracedGraph, t: Tracer) -> tuple[int, list[bool]]:
    """Return the weight of a minimum cut and, for each node, whether it is on the first side of it."""
    net = Contraction(g)
    n = g.size()
    best = -1
    side: list[int] = []
    for number in range(1, n):
        t.set("phase", number)
        if number > 1:
            for u in range(n):  # wipe the last phase's marks and numbers
                if net.alive[u]:
                    g.mark_node(u, "idle")
                    if net.shown[u]:
                        net.shown[u] = False
                        g.set_value(u, None)
        before, last, cut = phase(net)
        t.set("cut of the phase", cut)
        t.note(f"Cut of the phase: {names(g, net.members[last])} against the rest, weight {cut}")
        if best == -1 or cut < best:
            best = cut
            side = list(net.members[last])
            t.set("best cut", best)
        net.merge(before, last)

    # Show the best cut on the original graph.
    on_side = [False] * n
    for u in side:
        on_side[u] = True
    for u in range(n):
        if net.shown[u]:
            g.set_value(u, None)
        g.mark_node(u, "visited" if on_side[u] else "idle")
    for k in range(len(net.original)):
        u, v = net.tail[k], net.head[k]
        if g.weight(u, v) != net.original[k]:
            g.set_weight(u, v, net.original[k])
        if on_side[u] != on_side[v]:
            g.mark_edge(u, v, "target")
        elif net.absorbed[k]:
            g.mark_edge(u, v, "idle")
    if n > 1:
        t.note(f"The lightest cut of any phase is a minimum cut: {names(g, side)} against the rest, weight {best}")
    return best, on_side


def run(input: dict, t: Tracer) -> None:
    min_cut(t.graph("g", input["graph"]), t)
