"""Dinic's maximum flow: layer the network by distance from the source, then fill every shortest path at once."""

from algoviz import TracedGraph, Tracer

FLOW, CAPACITY = 0, 1  # the two rows of the table


class FlowNetwork:
    """A directed graph whose edge weights are capacities, and the flow currently on each edge."""

    def __init__(self, g: TracedGraph, t: Tracer) -> None:
        self.g = g
        self.t = t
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
            self.touching[self.tail[k]].append(k)
            self.touching[self.head[k]].append(k)
        self.level = [-1] * g.size()  # how many edges from the source, or -1 if out of reach
        self.next_edge = [0] * g.size()  # where each node resumes in its list of edges
        self.dead_end = [False] * g.size()
        self.explained = False  # whether the note about dead ends has been shown

    def other_end(self, k: int, u: int) -> int:
        return self.head[k] if self.tail[k] == u else self.tail[k]

    def room(self, k: int, u: int) -> int:
        """How much more can leave u along edge k: spare capacity forwards, or flow to cancel backwards."""
        return self.capacity[k] - self.flow[k] if self.tail[k] == u else self.flow[k]

    def show(self, k: int) -> None:
        """Colour edge k by how full it is."""
        if self.flow[k] == self.capacity[k]:
            self.g.mark_edge(self.tail[k], self.head[k], "rejected")  # full: no room left forwards
        elif self.flow[k] > 0:
            self.g.mark_edge(self.tail[k], self.head[k], "visited")
        else:
            self.g.mark_edge(self.tail[k], self.head[k], "idle")

    def find_levels(self, source: int, sink: int) -> bool:
        """Breadth-first search using only edges with room: give every node it reaches its level.

        Returns whether the sink was reached, and stops there: nothing as far away as the sink
        can be on a shortest path to it. Each node's pointer goes back to its first edge.
        """
        n = self.g.size()
        for u in range(n):
            if self.dead_end[u]:
                self.dead_end[u] = False
                self.g.mark_node(u, "idle")
        shown = [self.level[u] != -1 for u in range(n)]
        self.level = [-1] * n
        self.next_edge = [0] * n
        self.level[source] = 0
        self.g.set_value(source, 0)
        queue = [source]
        for u in queue:  # the list grows while it is being read: it is the queue
            if self.level[sink] != -1:
                break
            for k in self.touching[u]:
                v = self.other_end(k, u)
                if self.room(k, u) > 0 and self.level[v] == -1 and self.level[sink] == -1:
                    self.g.inspect(self.tail[k], self.head[k])
                    self.level[v] = self.level[u] + 1
                    self.g.set_value(v, self.level[v])
                    queue.append(v)
        for u in range(n):
            if shown[u] and self.level[u] == -1:
                self.g.set_value(u, None)  # reached in the last phase, out of reach now
        return self.level[sink] != -1

    def send(self, u: int, sink: int, limit: int) -> int:
        """Depth-first search: send up to `limit` from u to the sink along one path that gains a level at every step.

        Returns how much was sent. An edge that turns out to be useless is never looked at
        again in this phase, because the node's pointer has moved past it.
        """
        if u == sink:
            self.t.set("bottleneck", limit)
            return limit
        self.t.enter("send", node=self.g.label(u), limit=limit)
        while self.next_edge[u] < len(self.touching[u]):
            k = self.touching[u][self.next_edge[u]]
            v = self.other_end(k, u)
            if self.room(k, u) > 0 and self.level[v] == self.level[u] + 1 and not self.dead_end[v]:
                self.g.mark_edge(self.tail[k], self.head[k], "path")
                sent = self.send(v, sink, min(limit, self.room(k, u)))
                if sent > 0:
                    self.push(k, u, sent)
                    self.t.exit()
                    return sent  # the pointer stays: this edge may have room for the next path too
                self.show(k)
                if not self.explained:
                    self.explained = True
                    self.t.note(
                        f"Nothing more can leave {self.g.label(v)} in this phase. {self.g.label(u)}'s pointer moves on, "
                        f"so the phase never tries {self.g.label(self.tail[k])} → {self.g.label(self.head[k])} again"
                    )
            self.next_edge[u] += 1
        if self.level[u] > 0:
            self.dead_end[u] = True  # nothing more can leave u in this phase
            self.g.mark_node(u, "rejected")
        self.t.exit()
        return 0

    def push(self, k: int, u: int, amount: int) -> None:
        """Send `amount` more out of u along edge k. Against the edge's direction, that removes flow."""
        if self.tail[k] != u:
            self.t.note(
                f"The path runs backwards along {self.g.label(self.tail[k])} → {self.g.label(self.head[k])}: "
                f"{amount} of that edge's flow is sent another way"
            )
        self.flow[k] += amount if self.tail[k] == u else -amount
        self.table.set(FLOW, k, self.flow[k])
        self.show(k)


def max_flow(g: TracedGraph, t: Tracer, source: int, sink: int) -> tuple[int, list[int], list[bool], int]:
    """Return the value of a maximum flow, the flow on each edge, which nodes are on the source's
    side of a minimum cut, and the number of phases it took."""
    net = FlowNetwork(g, t)
    g.mark_node(sink, "target")
    total = 0
    t.set("total flow", 0)
    everything = sum(c for u, c in zip(net.tail, net.capacity) if u == source)  # no flow can exceed what leaves the source

    phases = 0
    while net.find_levels(source, sink):
        phases += 1
        t.set("phase", phases)
        # A blocking flow: keep sending along level-gaining paths until none is left.
        sent = net.send(source, sink, everything)
        while sent > 0:
            total += sent
            t.set("total flow", total)
            sent = net.send(source, sink, everything)

    t.note("The sink has no level: no path with room is left. The nodes with a level are the source's side of a minimum cut")
    source_side = [net.level[u] != -1 for u in range(g.size())]
    for u in range(g.size()):
        if source_side[u]:
            g.mark_node(u, "visited")
    cut = 0
    for k in range(len(net.capacity)):
        if source_side[net.tail[k]] and not source_side[net.head[k]]:
            g.mark_edge(net.tail[k], net.head[k], "target")
            cut += net.capacity[k]
    t.set("cut capacity", cut)
    return total, net.flow, source_side, phases


def run(input: dict, t: Tracer) -> None:
    max_flow(t.graph("g", input["graph"]), t, input["source"], input["sink"])
