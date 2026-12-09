"""Heavy-light decomposition: cut a tree into chains so that any path crosses only O(log n) of them, and lay each chain out as one stretch of an array."""

from algoviz import TracedArray, TracedGraph, Tracer

NONE = -1


class HeavyLight:
    """Path sums on a rooted tree whose nodes carry values.

    Every node's heavy child is the child with the largest subtree; the edge to it is heavy and
    the edges to its other children are light. Heavy edges join into chains. The chains are laid
    out one after another in `base`, each from its top node down, so every chain, and every
    stretch of one, is a contiguous range. Going down a light edge at least halves the subtree,
    so a path from any node to the root crosses at most log2(n) light edges.
    """

    def __init__(self, t: Tracer, tree: TracedGraph, root: int, values: TracedArray) -> None:
        self.t = t
        self.tree = tree
        self.values = values
        self.n = tree.size()
        self.parent = [NONE] * self.n
        self.depth = [0] * self.n
        self.size = [0] * self.n
        self.heavy = [NONE] * self.n
        self.children: list[list[int]] = [[] for _ in range(self.n)]
        self.head = [0] * self.n  # the top node of each node's chain
        self.pos = [0] * self.n  # each node's position in base
        self.node_at = [0] * self.n  # the node at each position of base
        self.base = t.array("base", [0] * self.n)
        self.prefix = t.array("prefix", [0] * (self.n + 1))
        self.next_pos = 0
        self.marked: list[int] = []  # nodes the last query marked
        t.legend("tree", "Heavy edge")
        t.legend("pivot", "Chain head")
        self.t.note("Depth-first: the size of every subtree (beside each node), and each node's heavy child")
        self._sizes(root)
        self.t.note("Lay out the chains: follow heavy edges first, so a chain fills consecutive positions (now beside each node)")
        self.tree.mark_node(root, "pivot")
        self._decompose(root, root)
        self._prefix_sums()

    def _sizes(self, u: int) -> None:
        """The size of u's subtree, and its heavy child: the child with the largest subtree (the first, on a tie)."""
        self.size[u] = 1
        for v in self.tree.neighbors(u):
            if v == self.parent[u]:
                continue
            self.parent[v] = u
            self.depth[v] = self.depth[u] + 1
            self.children[u].append(v)
            self._sizes(v)
            self.size[u] += self.size[v]
            if self.heavy[u] == NONE or self.size[v] > self.size[self.heavy[u]]:
                self.heavy[u] = v
        self.tree.set_value(u, self.size[u])

    def _decompose(self, u: int, head: int) -> None:
        """Give u the next position, continue its chain down the heavy edge, then start a new chain at each light child."""
        self.head[u] = head
        self.pos[u] = self.next_pos
        self.node_at[self.next_pos] = u
        self.next_pos += 1
        self.tree.set_value(u, self.pos[u])
        value = self.values.get(u)
        self.base.set(self.pos[u], value)
        if self.heavy[u] != NONE:
            self.tree.mark_edge(u, self.heavy[u], "tree")
            self._decompose(self.heavy[u], head)
        for v in self.children[u]:
            if v != self.heavy[u]:
                self.tree.mark_node(v, "pivot")  # a light child starts a chain of its own
                self._decompose(v, v)

    def _prefix_sums(self) -> None:
        """prefix[i] is the sum of base[0..i-1], so any stretch of base sums with two reads."""
        self.t.note("Prefix sums over base: the sum of base[l..r] is prefix[r + 1] - prefix[l]")
        running = 0
        for i in range(self.n):
            running += self.base.get(i)
            self.prefix.set(i + 1, running)

    def path_sum(self, u: int, v: int) -> int:
        """The sum of the values on the path from u to v: one chain segment at a time."""
        for node in self.marked:
            self.tree.mark_node(node, "pivot" if self.head[node] == node else "idle")
        self.marked = []
        self.t.note(f"Path from {self.tree.label(u)} to {self.tree.label(v)}")
        self._mark(u, "target")
        self._mark(v, "target")
        total = 0
        segments = 0
        while self.head[u] != self.head[v]:
            # The node whose chain head is deeper climbs: its whole stretch up to that head is on the path.
            if self.depth[self.head[u]] < self.depth[self.head[v]]:
                u, v = v, u
            top = self.head[u]
            total += self._segment(self.pos[top], self.pos[u])
            segments += 1
            self.t.set("segments", segments)
            u = self.parent[top]  # cross the light edge above the chain
        if self.depth[u] > self.depth[v]:
            u, v = v, u
        self.t.note("Both ends are on one chain now: one last stretch")
        total += self._segment(self.pos[u], self.pos[v])
        segments += 1
        self.t.set("segments", segments)
        self.t.set("sum", total)
        self.base.range("segment", 0, -1)
        return total

    def _segment(self, lo: int, hi: int) -> int:
        """The sum of base[lo..hi], a stretch of one chain, from two prefix sums."""
        self.base.range("segment", lo, hi)
        for i in range(lo, hi + 1):
            self._mark(self.node_at[i], "path")
        upper = self.prefix.get(hi + 1)
        lower = self.prefix.get(lo)
        return upper - lower

    def _mark(self, node: int, state: str) -> None:
        self.tree.mark_node(node, state)
        if node not in self.marked:
            self.marked.append(node)


def run(input: dict, t: Tracer) -> None:
    tree = t.graph("tree", input["tree"])
    values = t.array("values", input["values"])
    decomposition = HeavyLight(t, tree, input["root"], values)
    for u, v in input["queries"]:
        decomposition.path_sum(u, v)
