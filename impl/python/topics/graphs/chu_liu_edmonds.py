"""Chu-Liu/Edmonds: the cheapest set of edges that reaches every node from a root, by choosing and contracting cycles."""

from algoviz import TracedGraph, Tracer


class Arborescence:
    """A directed weighted graph, the root, and what the contractions have done to it so far.

    An edge of a contracted graph is still one of the original edges, with its ends renamed:
    a node made by contracting a cycle gets a new number from n upwards.
    """

    def __init__(self, g: TracedGraph, t: Tracer, root: int) -> None:
        self.g = g
        self.t = t
        self.root = root
        n = g.size()
        self.tail = [u for u, _, _ in g.edges()]
        self.head = [v for _, v, _ in g.edges()]
        self.original = [int(w) for _, _, w in g.edges()]
        self.state = ["idle"] * len(self.original)  # how each edge is marked
        self.members = [[u] for u in range(n)]  # the original nodes inside each node, contracted ones included
        self.taken = [0] * n  # how much has been taken off every edge into each original node
        self.contractions = 0

    def paint(self, k: int, state: str) -> None:
        if self.state[k] != state:
            self.state[k] = state
            self.g.mark_edge(self.tail[k], self.head[k], state)

    def names(self, group: list[int]) -> str:
        labels = [self.g.label(u) for u in sorted(group)]
        return labels[0] if len(labels) == 1 else ", ".join(labels[:-1]) + " and " + labels[-1]

    def solve(self, nodes: list[int], edges: list[tuple[int, int, int, int]], depth: int) -> list[int] | None:
        """The original edges of a cheapest arborescence of this graph, or None if some node cannot be reached.

        `edges` are (tail, head, weight, original edge) with the ends as numbered in this graph.
        """
        self.t.enter("solve", depth=depth, nodes=len(nodes))
        # Every node but the root takes its cheapest incoming edge (the first, if several tie).
        cheapest = {v: -1 for v in nodes}  # an index into `edges`
        for i, (u, v, w, k) in enumerate(edges):
            if v != self.root:
                self.g.inspect(self.tail[k], self.head[k])
                if cheapest[v] == -1 or w < edges[cheapest[v]][2]:
                    cheapest[v] = i
        for v in nodes:
            if v == self.root:
                continue
            if cheapest[v] == -1:
                self.t.note(f"No edge leads into {self.names(self.members[v])} from anywhere else, so the root cannot reach it")
                for x in self.members[v]:
                    self.g.mark_node(x, "rejected")
                self.t.exit()
                return None
            self.paint(edges[cheapest[v]][3], "frontier")

        cycle = self.find_cycle(nodes, {v: edges[cheapest[v]][0] for v in nodes if v != self.root})
        if not cycle:
            self.t.exit()
            return [edges[cheapest[v]][3] for v in nodes if v != self.root]

        # Contract the cycle into one new node. An edge entering the cycle at v now costs what it
        # would add to the cycle: its weight less the weight of v's own choice, which it replaces.
        inside = set(cycle)
        group = [x for v in cycle for x in self.members[v]]
        self.t.note(f"The cheapest edges into {self.names(group)} form a cycle: contract it into one node")
        for v in cycle:
            self.paint(edges[cheapest[v]][3], "active")
        merged = len(self.members)
        self.members.append(group)
        self.contractions += 1
        contracted = []
        for u, v, w, k in edges:
            if u in inside and v in inside:
                if self.state[k] != "active":
                    self.paint(k, "rejected")  # inside the cycle: it can never be needed
            elif v in inside:
                reduced = w - edges[cheapest[v]][2]
                if reduced != w:
                    self.g.set_weight(self.tail[k], self.head[k], reduced)
                contracted.append((u, merged, reduced, k))
            elif u in inside:
                contracted.append((merged, v, w, k))
            else:
                contracted.append((u, v, w, k))
        for v in cycle:
            for x in self.members[v]:
                self.taken[x] += edges[cheapest[v]][2]
                self.g.set_value(x, self.taken[x])
        rest = [v for v in nodes if v not in inside] + [merged]

        chosen = self.solve(rest, contracted, depth + 1)
        if chosen is None:
            self.t.exit()
            return None
        # Expand: exactly one chosen edge enters the cycle. At the node where it enters, it
        # replaces that node's own choice; every other edge of the cycle stays.
        head_here = {k: v for _, v, _, k in edges}
        entry = next(k for k in chosen if head_here[k] in inside)
        dropped = edges[cheapest[head_here[entry]]][3]
        self.t.note(
            f"Expand {self.names(group)}: {self.g.label(self.tail[entry])} → {self.g.label(self.head[entry])} enters it, "
            f"so {self.g.label(self.tail[dropped])} → {self.g.label(self.head[dropped])} leaves the cycle"
        )
        self.paint(dropped, "rejected")
        self.t.exit()
        return chosen + [edges[cheapest[v]][3] for v in cycle if edges[cheapest[v]][3] != dropped]

    def find_cycle(self, nodes: list[int], parent: dict[int, int]) -> list[int]:
        """Follow each node's chosen edge backwards. Return the nodes of the first cycle met, in edge order, or []."""
        walk = {v: -1 for v in nodes}  # which walk first reached each node
        for number, start in enumerate(nodes):
            v = start
            while v != self.root and walk[v] == -1:
                walk[v] = number
                v = parent[v]
            if v != self.root and walk[v] == number:
                cycle = [v]
                u = parent[v]
                while u != v:
                    cycle.append(u)
                    u = parent[u]
                cycle.reverse()
                return cycle
        return []


def min_arborescence(g: TracedGraph, t: Tracer, root: int) -> tuple[list[int] | None, int]:
    """Return the edges (indices in input order) of a cheapest arborescence rooted at `root`, or None
    if some node cannot be reached, and how many cycles were contracted."""
    a = Arborescence(g, t, root)
    g.mark_node(root, "pivot")
    edges = [(a.tail[k], a.head[k], a.original[k], k) for k in range(len(a.original))]
    chosen = a.solve(list(range(g.size())), edges, 0)
    if chosen is None:
        return None, a.contractions

    # Show the answer on the original weights.
    for u in range(g.size()):
        if a.taken[u] > 0:
            g.set_value(u, None)
    for k in range(len(a.original)):
        if g.weight(a.tail[k], a.head[k]) != a.original[k]:
            g.set_weight(a.tail[k], a.head[k], a.original[k])
    in_answer = [False] * len(a.original)
    total = 0
    for k in chosen:
        in_answer[k] = True
        total += a.original[k]
    for k in range(len(a.original)):
        if in_answer[k]:
            a.paint(k, "tree")
        elif a.state[k] != "rejected":
            a.paint(k, "idle")
    t.set("total weight", total)
    return sorted(chosen), a.contractions


def run(input: dict, t: Tracer) -> None:
    min_arborescence(t.graph("g", input["graph"]), t, input["root"])
