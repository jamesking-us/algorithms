"""Push-relabel maximum flow: flood the network from a raised source, then let each node pass its surplus downhill."""

from algoviz import TracedGraph, Tracer

HEIGHT, EXCESS = 0, 1  # the two rows of the table


class Preflow:
    """A directed graph whose edge weights are capacities, with a height and an excess at each node.

    The flow on an edge may leave a node holding more than it passes on: that surplus is its excess.
    """

    def __init__(self, g: TracedGraph, t: Tracer) -> None:
        self.g = g
        self.t = t
        self.tail = [u for u, _, _ in g.edges()]
        self.head = [v for _, v, _ in g.edges()]
        self.capacity = [int(c) for _, _, c in g.edges()]
        self.flow = [0] * len(self.capacity)
        n = g.size()
        self.touching: list[list[int]] = [[] for _ in range(n)]  # the edges into and out of each node
        self.height = [0] * n
        self.excess = [0] * n
        self.current = [0] * n  # where each node resumes in its list of edges
        self.table = t.table("nodes", ["height", "excess"], [g.label(u) for u in range(n)])
        self.active = t.queue("active", of="g")
        self.queued = [False] * n
        self.explained = False  # whether the note about returning flow to the source has been shown
        for k in range(len(self.capacity)):
            g.label_edge(self.tail[k], self.head[k], f"0/{self.capacity[k]}")
            self.touching[self.tail[k]].append(k)
            self.touching[self.head[k]].append(k)
        for u in range(n):
            self.table.set(HEIGHT, u, 0)
            self.table.set(EXCESS, u, 0)

    def other_end(self, k: int, u: int) -> int:
        return self.head[k] if self.tail[k] == u else self.tail[k]

    def room(self, k: int, u: int) -> int:
        """How much more can leave u along edge k: spare capacity forwards, or flow to cancel backwards."""
        return self.capacity[k] - self.flow[k] if self.tail[k] == u else self.flow[k]

    def push(self, k: int, u: int, amount: int) -> None:
        """Move `amount` of u's excess along edge k. Against the edge's direction, that removes flow."""
        v = self.other_end(k, u)
        self.flow[k] += amount if self.tail[k] == u else -amount
        self.g.label_edge(self.tail[k], self.head[k], f"{self.flow[k]}/{self.capacity[k]}")
        if self.flow[k] == self.capacity[k]:
            self.g.mark_edge(self.tail[k], self.head[k], "rejected")  # full: no room left forwards
        elif self.flow[k] > 0:
            self.g.mark_edge(self.tail[k], self.head[k], "visited")
        else:
            self.g.mark_edge(self.tail[k], self.head[k], "idle")
        self.excess[u] -= amount
        self.table.set(EXCESS, u, self.excess[u])
        self.excess[v] += amount
        self.table.set(EXCESS, v, self.excess[v])

    def set_height(self, u: int, h: int) -> None:
        self.height[u] = h
        self.table.set(HEIGHT, u, h)
        self.g.set_value(u, h)

    def relabel(self, u: int) -> None:
        """Raise u to one above its lowest neighbour that it can still send to."""
        lowest = -1
        for k in self.touching[u]:
            v = self.other_end(k, u)
            if self.room(k, u) > 0 and (lowest == -1 or self.height[v] < lowest):
                lowest = self.height[v]
        self.set_height(u, lowest + 1)

    def activate(self, v: int) -> None:
        if not self.queued[v]:
            self.queued[v] = True
            self.active.push(v)
            self.g.mark_node(v, "frontier")

    def discharge(self, u: int, source: int, sink: int) -> None:
        """Push u's excess downhill, one step at a time, raising u whenever nothing below it has room."""
        self.g.mark_node(u, "active")
        while self.excess[u] > 0:
            if self.current[u] == len(self.touching[u]):
                self.relabel(u)
                self.current[u] = 0
                continue
            k = self.touching[u][self.current[u]]
            v = self.other_end(k, u)
            if self.room(k, u) > 0:
                self.g.inspect(self.tail[k], self.head[k])
                if self.height[u] == self.height[v] + 1:
                    if v == source and not self.explained:
                        self.explained = True
                        self.t.note(f"{self.g.label(u)} is higher than the source: its surplus goes back where it came from")
                    self.push(k, u, min(self.excess[u], self.room(k, u)))
                    if v != source and v != sink:
                        self.activate(v)
                    continue
            self.current[u] += 1
        self.g.mark_node(u, "idle")


def max_flow(g: TracedGraph, t: Tracer, source: int, sink: int) -> tuple[int, list[int], list[bool]]:
    """Return the value of a maximum flow, the flow on each edge, and which nodes are on the source's side of a minimum cut."""
    net = Preflow(g, t)
    n = g.size()
    g.mark_node(sink, "target")
    for u in range(n):
        g.set_value(u, 0)
    net.set_height(source, n)
    for k in net.touching[source]:
        if net.tail[k] == source:
            net.push(k, source, net.capacity[k])  # fill every edge out of the source
            if net.head[k] != sink:
                net.activate(net.head[k])

    while not net.active.empty():
        u = net.active.pop()
        net.queued[u] = False
        net.discharge(u, source, sink)

    total = net.excess[sink]
    t.set("total flow", total)
    # Some height between 0 and n is empty, and flow never goes down more than one step:
    # nothing can cross that gap, so the nodes above it are the source's side of a minimum cut.
    gap = 1
    while any(net.height[u] == gap for u in range(n)):
        gap += 1
    t.note(f"No node has excess and none is at height {gap}. The nodes above that gap are the source's side of a minimum cut")
    source_side = [net.height[u] > gap for u in range(n)]
    for u in range(n):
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
