"""Hopcroft-Karp: a largest matching in a bipartite graph, growing along many shortest augmenting paths per phase."""

from algoviz import TracedGraph, Tracer


class Matching:
    """A bipartite graph whose first `left` nodes are the left side, and a matching in it.

    Every edge joins a left node to a right node. The matching starts empty.
    """

    def __init__(self, g: TracedGraph, t: Tracer, left: int) -> None:
        self.g = g
        self.t = t
        self.left = left
        self.adj: list[list[int]] = [[] for _ in range(left)]  # the right nodes beside each left node
        for u, v, _ in g.edges():
            self.adj[min(u, v)].append(max(u, v))
        self.mate = [-1] * g.size()  # the node each node is matched with, or -1 if it is free
        self.layer = [-1] * g.size()  # the node's layer in this phase, or -1 if it has none or is used up
        self.size = 0

    def find_layers(self) -> bool:
        """Breadth-first search from every free left node at once.

        It goes right along edges outside the matching and comes back left along edges in it,
        one layer at a time, and stops at the first layer that holds a free right node.
        Returns whether there is one: if so, the layers contain every shortest augmenting path.
        """
        n = self.g.size()
        shown = [self.layer[x] != -1 for x in range(n)]
        self.layer = [-1] * n
        frontier = []
        for u in range(self.left):
            if self.mate[u] == -1:
                self.layer[u] = 0
                self.g.set_value(u, 0)
                frontier.append(u)

        found = False
        depth = 0
        while frontier and not found:
            reached = []  # the matched right nodes of the next layer
            for u in frontier:
                for v in self.adj[u]:
                    if self.layer[v] == -1:
                        self.g.inspect(u, v)
                        self.layer[v] = depth + 1
                        self.g.set_value(v, depth + 1)
                        if self.mate[v] == -1:
                            found = True
                        else:
                            reached.append(v)
            frontier = []
            if not found:
                for v in reached:
                    u = self.mate[v]  # the only way on from a matched right node is back along its matched edge
                    self.g.inspect(v, u)
                    self.layer[u] = depth + 2
                    self.g.set_value(u, depth + 2)
                    frontier.append(u)
            depth += 2

        for x in range(n):
            if shown[x] and self.layer[x] == -1:
                self.g.set_value(x, None)
        return found

    def use(self, x: int) -> None:
        """Take x out of the layers: no other path of this phase may pass through it."""
        self.layer[x] = -1
        self.g.set_value(x, None)

    def augment(self, u: int) -> bool:
        """Depth-first search from left node u for a free right node, gaining one layer at every step.

        On the way back, every edge of the path changes sides: u takes the right node it
        stepped to, and that node's old partner has already taken another.
        """
        self.t.enter("augment", node=self.g.label(u))
        for v in self.adj[u]:
            if self.layer[v] == self.layer[u] + 1:
                self.g.mark_edge(u, v, "tree")
                partner = self.mate[v]
                if partner == -1:
                    self.g.mark_node(v, "done")  # a free right node: the path ends here
                # A matched right node leads on only along its matched edge, and only to the next layer.
                if partner == -1 or (self.layer[partner] == self.layer[v] + 1 and self.augment(partner)):
                    if partner != -1:
                        self.g.mark_edge(partner, v, "idle")  # no longer in the matching
                    self.mate[u] = v
                    self.mate[v] = u
                    self.g.mark_edge(u, v, "path")
                    self.use(v)
                    self.use(u)
                    self.t.exit()
                    return True
                self.g.mark_edge(u, v, "idle")
                self.use(v)  # nothing beyond v: no later search needs to try it
        self.use(u)
        self.t.exit()
        return False

    def grow(self) -> int:
        """Run phases until no augmenting path is left. Returns the number of phases."""
        phases = 0
        self.t.set("matched", 0)
        while self.find_layers():
            phases += 1
            self.t.set("phase", phases)
            for u in range(self.left):
                if self.mate[u] == -1 and self.augment(u):
                    self.g.mark_node(u, "done")
                    self.size += 1
                    self.t.set("matched", self.size)
        return phases

    def explain(self) -> list[int]:
        """Say why the matching cannot grow. Returns the left nodes the last search reached.

        If some left node is free, those nodes have fewer neighbours than there are of them.
        """
        crowd = [u for u in range(self.left) if self.layer[u] != -1]
        if not crowd:
            if 2 * self.left == self.g.size():
                self.t.note("Every node is matched: the matching is perfect")
            else:
                self.t.note("Every left node is matched, so no larger matching exists")
            return crowd
        beside = [v for v in range(self.left, self.g.size()) if self.layer[v] != -1]
        for u in crowd:
            self.g.mark_node(u, "target")
        self.t.note(
            f"No free right node can be reached, so no larger matching exists. On the left, {self.names(crowd)} "
            f"can be matched only with {self.names(beside)}: {len(crowd)} into {len(beside)} does not go"
        )
        return crowd

    def names(self, nodes: list[int]) -> str:
        """The labels of the nodes as a phrase: "a", "a and b", "a, b and c"; "nothing" if there are none."""
        labels = [self.g.label(x) for x in nodes]
        if not labels:
            return "nothing"
        if len(labels) == 1:
            return labels[0]
        return ", ".join(labels[:-1]) + " and " + labels[-1]


def maximum_matching(g: TracedGraph, t: Tracer, left: int) -> tuple[list[int], int, list[int]]:
    """Return each node's partner (-1 if it has none), the number of phases, and the left set that shows the matching is maximum."""
    matching = Matching(g, t, left)
    phases = matching.grow()
    crowd = matching.explain()
    return matching.mate, phases, crowd


def run(input: dict, t: Tracer) -> None:
    maximum_matching(t.graph("g", input["graph"]), t, input["left"])
