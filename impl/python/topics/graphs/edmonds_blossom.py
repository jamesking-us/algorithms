"""Edmonds' blossom algorithm: a largest matching in any graph, shrinking odd cycles so that augmenting paths can be found."""

from algoviz import TracedGraph, Tracer


class Blossom:
    """An undirected graph and a matching in it, grown one augmenting path at a time.

    A search from a free root builds a tree of alternating paths. Even nodes are an even number of
    steps from the root (the root itself, and nodes reached along a matched edge); odd nodes are
    reached along an unmatched edge. An edge between two even nodes closes an odd cycle, a blossom:
    every node on it can be reached with an even number of steps one way round or the other, so the
    whole cycle is treated as one even node, its base. `base[v]` is the base of the outermost blossom
    holding v, and `parent` remembers how to walk round it when the path is finally flipped.
    """

    def __init__(self, g: TracedGraph, t: Tracer) -> None:
        self.g = g
        self.t = t
        n = g.size()
        self.match = [-1] * n  # each node's partner, or -1 if it is free
        self.parent = [-1] * n  # an odd node's predecessor on the alternating path back to the root
        self.base = list(range(n))
        self.even = [False] * n
        self.in_blossom = [False] * n
        self.root = -1
        self.queue = t.queue("queue", of="g")
        self.node_shown = ["idle"] * n
        self.edge_shown = [["idle"] * n for _ in range(n)]

    # -- what the picture shows ----------------------------------------------------------------

    def paint(self, v: int) -> None:
        """Mark node v by its role in the search, if that changed."""
        if v == self.root:
            state = "pivot"
        elif self.in_blossom[v]:
            state = "target"
        elif self.even[v]:
            state = "frontier"
        elif self.parent[v] != -1:
            state = "visited"
        elif self.match[v] != -1:
            state = "path"
        else:
            state = "idle"
        if self.node_shown[v] != state:
            self.node_shown[v] = state
            self.g.mark_node(v, state)

    def paint_edge(self, u: int, v: int, state: str) -> None:
        if self.edge_shown[u][v] != state:
            self.edge_shown[u][v] = state
            self.edge_shown[v][u] = state
            self.g.mark_edge(u, v, state)

    def names(self, nodes: list[int]) -> str:
        return " ".join(self.g.label(v) for v in nodes)

    # -- the search ----------------------------------------------------------------------------

    def common_base(self, a: int, b: int) -> int:
        """The base where the tree paths from two even nodes back to the root first meet."""
        seen = [False] * self.g.size()
        while True:
            a = self.base[a]
            seen[a] = True
            if self.match[a] == -1:
                break  # a is the root
            a = self.parent[self.match[a]]
        while True:
            b = self.base[b]
            if seen[b]:
                return b
            b = self.parent[self.match[b]]

    def mark_cycle(self, v: int, top: int, child: int, cycle: list[bool]) -> None:
        """Walk from even node v up to the base `top`, flagging the blossoms passed.

        Each odd node on the way gets `child` as its new parent, so that later a path can leave it
        in the other direction round the cycle.
        """
        while self.base[v] != top:
            cycle[self.base[v]] = True
            cycle[self.base[self.match[v]]] = True
            self.parent[v] = child
            child = self.match[v]
            v = self.parent[self.match[v]]

    def shrink(self, v: int, w: int) -> None:
        """Edge v-w joins two even nodes: shrink the odd cycle it closes into one blossom."""
        n = self.g.size()
        top = self.common_base(v, w)
        cycle = [False] * n
        self.mark_cycle(v, top, w, cycle)
        self.mark_cycle(w, top, v, cycle)
        self.paint_edge(v, w, "target")
        for i in range(n):
            if cycle[self.base[i]]:
                self.base[i] = top
                if not self.even[i]:
                    self.even[i] = True  # an odd node of the blossom can now be left by an unmatched edge
                    self.queue.push(i)
        members = [i for i in range(n) if self.base[i] == top]
        for i in members:
            self.in_blossom[i] = True
            self.paint(i)
        self.t.note(f"Odd cycle: blossom {self.names(members)} shrinks into its base {self.g.label(top)}, an even node")

    def find_path(self, root: int) -> int:
        """Search from a free root. Returns the free node an augmenting path reaches, or -1."""
        self.root = root
        self.even[root] = True
        self.paint(root)
        self.queue.push(root)
        while not self.queue.empty():
            v = self.queue.pop()
            self.g.mark_node(v, "active")
            self.node_shown[v] = "active"
            for w in self.g.neighbors(v):
                if self.base[v] == self.base[w] or self.match[v] == w:
                    continue  # inside one blossom, or the matched edge already in the tree
                if w == root or (self.match[w] != -1 and self.parent[self.match[w]] != -1):
                    self.shrink(v, w)  # w is even too
                elif self.parent[w] == -1:
                    self.parent[w] = v
                    self.paint_edge(v, w, "tree")
                    self.paint(w)
                    if self.match[w] == -1:
                        while not self.queue.empty():
                            self.queue.pop()
                        return w
                    partner = self.match[w]
                    self.even[partner] = True
                    self.paint(partner)
                    self.queue.push(partner)
            self.paint(v)
        return -1

    def augment(self, end: int) -> None:
        """Flip every edge on the path from the root to the free node `end`."""
        path = []
        v = end
        while v != -1:
            path.append(v)
            path.append(self.parent[v])
            v = self.match[self.parent[v]]
        self.t.note(f"Augmenting path {self.names(path)}: every edge on it changes sides")
        v = end
        while v != -1:
            previous = self.parent[v]
            after = self.match[previous]
            if after != -1:
                self.paint_edge(previous, after, "idle")
            self.match[v] = previous
            self.match[previous] = v
            self.paint_edge(v, previous, "path")
            v = after

    def reset(self) -> None:
        """Forget the search: only the matching stays on screen."""
        n = self.g.size()
        self.root = -1
        for v in range(n):
            self.parent[v] = -1
            self.base[v] = v
            self.even[v] = False
            self.in_blossom[v] = False
        for v in range(n):
            self.paint(v)
        for u, v, _ in self.g.edges():
            self.paint_edge(u, v, "path" if self.match[u] == v else "idle")

    def grow(self, start: list[list[int]]) -> int:
        """Start from the given matched pairs and search from every free node. Returns the number of pairs."""
        for u, v in start:
            self.match[u] = v
            self.match[v] = u
            self.paint_edge(u, v, "path")
        for v in range(self.g.size()):
            self.paint(v)
        pairs = len(start)
        self.t.set("pairs", pairs)
        for root in range(self.g.size()):
            if self.match[root] == -1:
                end = self.find_path(root)
                if end != -1:
                    self.augment(end)
                    pairs += 1
                    self.t.set("pairs", pairs)
                else:
                    self.t.note(f"No augmenting path starts at {self.g.label(root)}: it stays free")
                self.reset()
        return pairs


def maximum_matching(g: TracedGraph, t: Tracer, start: list[list[int]]) -> list[int]:
    """Return each node's partner in a largest matching (-1 if it has none), starting from the pairs given."""
    blossom = Blossom(g, t)
    blossom.grow(start)
    return blossom.match


def run(input: dict, t: Tracer) -> None:
    t.legend("pivot", "Root")
    t.legend("frontier", "Even")
    t.legend("visited", "Odd")
    t.legend("target", "Blossom")
    t.legend("path", "Matched")
    maximum_matching(t.graph("g", input["graph"]), t, input["matching"])
