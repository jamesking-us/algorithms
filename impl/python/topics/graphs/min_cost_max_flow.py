"""Minimum-cost maximum flow: keep sending flow along the cheapest path that still has room."""

from algoviz import TracedGraph, Tracer


class CostNetwork:
    """A directed graph whose edge weights are costs per unit of flow, with a capacity and a flow on each edge."""

    def __init__(self, g: TracedGraph, capacity: list[int]) -> None:
        self.g = g
        self.tail = [u for u, _, _ in g.edges()]
        self.head = [v for _, v, _ in g.edges()]
        self.cost = [int(w) for _, _, w in g.edges()]
        self.capacity = list(capacity)
        self.flow = [0] * len(self.capacity)
        for k in range(len(self.capacity)):
            g.label_edge(self.tail[k], self.head[k], f"0/{self.capacity[k]} ${self.cost[k]}")

    def show(self, k: int) -> None:
        """Write flow/capacity and the cost on edge k, and colour it by how full it is."""
        self.g.label_edge(self.tail[k], self.head[k], f"{self.flow[k]}/{self.capacity[k]} ${self.cost[k]}")
        if self.flow[k] == self.capacity[k]:
            self.g.mark_edge(self.tail[k], self.head[k], "rejected")  # full: no room left forwards
        elif self.flow[k] > 0:
            self.g.mark_edge(self.tail[k], self.head[k], "visited")
        else:
            self.g.mark_edge(self.tail[k], self.head[k], "idle")

    def cheapest_paths(self, source: int, reached: list[bool]) -> tuple[list[int], list[int], list[int]]:
        """Bellman-Ford from the source over every direction that has room.

        Going forwards along an edge costs its cost; going backwards cancels flow and earns the
        cost back. Returns each node's cost from the source (meaningful where `reached` is set), the
        edge it was reached by, and the node at the far end of that edge (-1 where there is none).
        """
        n = self.g.size()
        for u in range(n):
            if reached[u]:
                reached[u] = False
                self.g.set_value(u, None)
        dist = [0] * n
        via = [-1] * n
        came_from = [-1] * n
        reached[source] = True
        self.g.set_value(source, 0)
        for _ in range(n - 1):
            changed = False
            for k in range(len(self.capacity)):
                for u, v, price in ((self.tail[k], self.head[k], self.cost[k]), (self.head[k], self.tail[k], -self.cost[k])):
                    room = self.capacity[k] - self.flow[k] if u == self.tail[k] else self.flow[k]
                    if room > 0 and reached[u] and (not reached[v] or dist[u] + price < dist[v]):
                        self.g.inspect(self.tail[k], self.head[k])
                        reached[v] = True
                        dist[v] = dist[u] + price
                        via[v] = k
                        came_from[v] = u
                        self.g.set_value(v, dist[v])
                        changed = True
            if not changed:
                break
        return dist, via, came_from


def min_cost_max_flow(g: TracedGraph, t: Tracer, capacity: list[int], source: int, sink: int) -> tuple[int, int, list[int]]:
    """Return the value of a maximum flow, the least total cost of any maximum flow, and the flow on each edge."""
    net = CostNetwork(g, capacity)
    g.mark_node(sink, "target")
    total = 0
    spent = 0
    t.set("total flow", 0)
    t.set("total cost", 0)
    reached = [False] * g.size()

    dist, via, came_from = net.cheapest_paths(source, reached)
    while reached[sink]:
        # Walk back from the sink: each step is (edge, the node the flow leaves).
        steps = []
        v = sink
        while v != source:
            steps.append((via[v], came_from[v]))
            v = came_from[v]
        steps.reverse()

        bottleneck = min(
            net.capacity[k] - net.flow[k] if u == net.tail[k] else net.flow[k] for k, u in steps
        )
        for k, u in steps:
            g.mark_edge(net.tail[k], net.head[k], "path")
        t.set("path cost", dist[sink])
        t.set("bottleneck", bottleneck)
        for k, u in steps:
            if net.tail[k] != u:
                t.note(
                    f"The path runs backwards along {g.label(net.tail[k])} → {g.label(net.head[k])}: "
                    f"{bottleneck} of that edge's flow is taken off it, and its cost of {net.cost[k]} a unit is refunded"
                )
                net.flow[k] -= bottleneck
            else:
                net.flow[k] += bottleneck
            net.show(k)
        total += bottleneck
        spent += bottleneck * dist[sink]
        t.set("total flow", total)
        t.set("total cost", spent)
        dist, via, came_from = net.cheapest_paths(source, reached)

    t.note("No path with room is left: the flow is as large as it can be, and no maximum flow costs less")
    return total, spent, net.flow


def run(input: dict, t: Tracer) -> None:
    min_cost_max_flow(t.graph("g", input["graph"]), t, input["capacity"], input["source"], input["sink"])
