"""A van Emde Boas tree: a set of integers below u split into sqrt(u) clusters of sqrt(u), plus a summary of which clusters are in use, so insert and successor take O(log log u)."""

from algoviz import TracedNode, TracedNodes, Tracer


class Veb:
    """One van Emde Boas structure over the universe 0..u-1, u = 2, 4, 16, 256, ...

    Its box shows its minimum and maximum (one number if they are equal, none if it is empty).
    The minimum is kept only here; every other value x is also in cluster high(x), as low(x).
    The summary is a structure over 0..sqrt(u)-1 holding the numbers of the clusters in use.
    Clusters and the summary are made the first time something goes into them.
    """

    def __init__(self, nodes: TracedNodes, u: int) -> None:
        self.u = u
        self.root_u = 2  # sqrt(u): u is 2 to the power of a power of two
        while self.root_u * self.root_u < u:
            self.root_u *= self.root_u
        self.box = nodes.create_keys([])
        self.box.note(f"u={u}")
        self.summary: Veb | None = None
        self.clusters: list[Veb | None] = [None] * self.root_u if u > 2 else []

    def empty(self) -> bool:
        return self.box.key_count() == 0

    def minimum(self) -> int:
        return self.box.key(0)

    def maximum(self) -> int:
        return self.box.key(self.box.key_count() - 1)

    def set_min_max(self, lo: int, hi: int) -> None:
        self.box.set_keys([lo] if lo == hi else [lo, hi])

    def high(self, x: int) -> int:
        """Which cluster x belongs to."""
        return x // self.root_u

    def low(self, x: int) -> int:
        """Where x is within its cluster."""
        return x % self.root_u

    def index(self, high: int, low: int) -> int:
        return high * self.root_u + low


class VanEmdeBoasTree:
    def __init__(self, t: Tracer, universe: int) -> None:
        self.t = t
        self.nodes = t.nodes("tree", "tree")
        self.root = Veb(self.nodes, universe)
        self.nodes.pointer("root", self.root.box)
        self.marked: list[TracedNode] = []  # boxes the last operation visited

    def insert(self, x: int) -> None:
        self._clear_marks()
        self.t.note(f"Insert {x}")
        self._insert(self.root, x)

    def _insert(self, v: Veb, x: int) -> None:
        self._visit(v)
        if v.empty():
            v.set_min_max(x, x)  # an empty structure takes x as its minimum and maximum, and nothing below changes
            return
        lo = v.minimum()
        hi = v.maximum()
        if x == lo or x == hi:
            return  # already in the set
        if x < lo:
            self.t.note(f"{x} is the new minimum here; the old minimum, {lo}, goes down instead")
            v.set_min_max(x, hi)
            x = lo
        if v.u > 2:
            h = v.high(x)
            cluster = self._cluster(v, h)
            if cluster.empty():
                # The only recursive call that does real work: the cluster's own insert is O(1).
                self.t.note(f"{x} goes to cluster {h} as {v.low(x)}. The cluster is empty: record {h} in the summary")
                self._insert(self._summary(v), h)
                self._visit(cluster)
                cluster.set_min_max(v.low(x), v.low(x))
            else:
                self.t.note(f"{x} goes to cluster {h} as {v.low(x)}")
                self._insert(cluster, v.low(x))
        if x > hi:
            v.set_min_max(v.minimum(), x)

    def _cluster(self, v: Veb, h: int) -> Veb:
        """Cluster h of v, made now if it has never been used."""
        cluster = v.clusters[h]
        if cluster is None:
            cluster = Veb(self.nodes, v.root_u)
            v.clusters[h] = cluster
            v.box.set_child(f"c{h}", cluster.box)
        return cluster

    def _summary(self, v: Veb) -> Veb:
        if v.summary is None:
            v.summary = Veb(self.nodes, v.root_u)
            v.box.set_child("summary", v.summary.box)
        return v.summary

    def successor(self, x: int) -> int | None:
        """The smallest value in the set that is larger than x, or None."""
        self._clear_marks()
        self.t.note(f"Successor of {x}")
        found = self._successor(self.root, x)
        self.t.set("successor", "none" if found is None else found)
        return found

    def _successor(self, v: Veb, x: int) -> int | None:
        self._visit(v)
        if v.empty():
            return None
        if v.u == 2:
            return 1 if x == 0 and v.maximum() == 1 else None
        lo = v.minimum()
        if x < lo:
            self.t.note(f"{x} is below the minimum here: the answer is the minimum, {lo}")
            return lo
        h = v.high(x)
        l = v.low(x)
        cluster = v.clusters[h]
        if cluster is not None and not cluster.empty():
            self._visit(cluster)
            if l < cluster.maximum():
                # The answer is in x's own cluster: one recursive call, and the summary is not needed.
                self.t.note(f"{x} is {l} in cluster {h}, below the cluster's maximum: look inside the cluster")
                offset = self._successor(cluster, l)
                return v.index(h, offset)
        # Otherwise it is the minimum of the next cluster in use, which the summary knows.
        self.t.note(f"Nothing after {x} in cluster {h}: ask the summary for the next cluster in use")
        if v.summary is None:
            return None
        next_cluster = self._successor(v.summary, h)
        if next_cluster is None:
            return None
        cluster = v.clusters[next_cluster]
        self._visit(cluster)
        self.t.note(f"The answer is the minimum of cluster {next_cluster}")
        offset = cluster.minimum()
        return v.index(next_cluster, offset)

    def _visit(self, v: Veb) -> None:
        if v.box not in self.marked:
            v.box.mark("active")
            self.marked.append(v.box)

    def _clear_marks(self) -> None:
        for box in self.marked:
            box.mark("idle")
        self.marked = []

    def to_list(self) -> list[int]:
        """The values in the set in increasing order, untraced."""
        out = []
        self._collect(self.root, 0, out)
        return sorted(out)

    def _collect(self, v: Veb | None, base: int, out: list[int]) -> None:
        """Every value but the minimum is in a cluster, except in a structure over 0..1, which holds both itself."""
        if v is None or v.empty():
            return
        out.append(base + v.box.peek_key(0))
        if v.u == 2:
            if v.box.key_count() == 2:
                out.append(base + v.box.peek_key(1))
            return
        for h, cluster in enumerate(v.clusters):
            self._collect(cluster, base + v.index(h, 0), out)


def apply(tree: VanEmdeBoasTree, operation: list) -> None:
    name = operation[0]
    if name == "insert":
        tree.insert(operation[1])
    elif name == "successor":
        tree.successor(operation[1])


def run(input: dict, t: Tracer) -> None:
    tree = VanEmdeBoasTree(t, input["universe"])
    for operation in input["operations"]:
        apply(tree, operation)
