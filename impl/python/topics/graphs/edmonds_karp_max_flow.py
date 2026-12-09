"""Edmonds-Karp maximum flow: keep pushing flow along the shortest path that still has room."""

from algoviz import TracedGraph, Tracer

FLOW, CAPACITY = 0, 1  # the two rows of the table


class FlowNetwork:
    """A directed graph whose edge weights are capacities, and the flow currently on each edge."""

    def __init__(self, g: TracedGraph, t: Tracer) -> None:
        self.g = g
        self.tail = [u for u, _, _ in g.edges()]
        self.head = [v for _, v, _ in g.edges()]
        self.capacity = [int(c) for _, _, c in g.edges()]
        self.flow = [0] * len(self.capacity)
        names = [f"{g.label(u)}→{g.label(v)}" for u, v, _ in g.edges()]
        self.table = t.table("edges", ["flow", "limit"], names)
        self.touching: list[list[int]] = [[] for _ in range(g.size())]  # the edges into and out of each node
        for k in range(len(self.capacity)):
            self.table.set(CAPACITY, k, self.capacity[k])
            self.table.set(FLOW, k, 0)
            g.label_edge(self.tail[k], self.head[k], f"0/{self.capacity[k]}")
            self.touching[self.tail[k]].append(k)
            self.touching[self.head[k]].append(k)

    def other_end(self, k: int, u: int) -> int:
        return self.head[k] if self.tail[k] == u else self.tail[k]

    def room(self, k: int, u: int) -> int:
        """How much more can leave u along edge k: spare capacity forwards, or flow to cancel backwards."""
        return self.capacity[k] - self.flow[k] if self.tail[k] == u else self.flow[k]

    def search(self, source: int, sink: int) -> list[int]:
        """Breadth-first search using only edges with room.

        Returns, for every node reached, the edge it was reached by (-1 for the source and for
        nodes not reached). The search stops as soon as it reaches the sink.
        """
        via = [-1] * self.g.size()
        queue = [source]
        for u in queue:  # the list grows while it is being read: it is the queue
            for k in self.touching[u]:
                v = self.other_end(k, u)
                if self.room(k, u) > 0 and v != source and via[v] == -1:
                    self.g.inspect(self.tail[k], self.head[k])
                    via[v] = k
                    queue.append(v)
                    if v == sink:
                        return via
        return via

    def push(self, k: int, u: int, amount: int) -> None:
        """Send `amount` more out of u along edge k. Against the edge's direction, that removes flow."""
        self.flow[k] += amount if self.tail[k] == u else -amount
        self.table.set(FLOW, k, self.flow[k])
        self.g.label_edge(self.tail[k], self.head[k], f"{self.flow[k]}/{self.capacity[k]}")
        if self.flow[k] == self.capacity[k]:
            self.g.mark_edge(self.tail[k], self.head[k], "rejected")  # full: no room left forwards
        elif self.flow[k] > 0:
            self.g.mark_edge(self.tail[k], self.head[k], "visited")
        else:
            self.g.mark_edge(self.tail[k], self.head[k], "idle")


def max_flow(g: TracedGraph, t: Tracer, source: int, sink: int) -> tuple[int, list[int], list[bool]]:
    """Return the value of a maximum flow, the flow on each edge, and which nodes are on the source's side of a minimum cut."""
    net = FlowNetwork(g, t)
    g.mark_node(sink, "target")
    total = 0
    t.set("total flow", 0)

    via = net.search(source, sink)
    while via[sink] != -1:
        # Walk back from the sink to recover the path: each step is (edge, the node the flow leaves).
        steps = []
        v = sink
        while v != source:
            u = net.other_end(via[v], v)
            steps.append((via[v], u))
            v = u
        steps.reverse()

        bottleneck = min(net.room(k, u) for k, u in steps)
        for k, u in steps:
            g.mark_edge(net.tail[k], net.head[k], "path")
        t.set("bottleneck", bottleneck)
        for k, u in steps:
            if net.tail[k] != u:
                t.note(
                    f"The path runs backwards along {g.label(net.tail[k])} → {g.label(net.head[k])}: "
                    f"{bottleneck} of that edge's flow is sent another way"
                )
            net.push(k, u, bottleneck)
        total += bottleneck
        t.set("total flow", total)
        via = net.search(source, sink)

    t.note("The search no longer reaches the sink. What it did reach is the source's side of a minimum cut")
    source_side = [u == source or via[u] != -1 for u in range(g.size())]
    for u in range(g.size()):
        if source_side[u]:
            g.mark_node(u, "visited")
    cut = 0
    for k in range(len(net.capacity)):
        if source_side[net.tail[k]] and not source_side[net.head[k]]:
            g.mark_edge(net.tail[k], net.head[k], "target")
            cut += net.capacity[k]
    t.set("cut capacity", cut)
    return total, net.flow, source_side


def run(input: dict, t: Tracer) -> None:
    max_flow(t.graph("g", input["graph"]), t, input["source"], input["sink"])
