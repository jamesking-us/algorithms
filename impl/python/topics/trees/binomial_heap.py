"""A binomial heap: a min-heap kept as a list of binomial trees, merged the way binary numbers are added."""

from algoviz import TracedNode, TracedNodes, Tracer


def binary(n: int) -> str:
    """The number written in base 2."""
    digits = ""
    while n > 0:
        digits = str(n % 2) + digits
        n //= 2
    return digits if digits else "0"


class BinomialHeap:
    """A min-heap of integers as a forest of binomial trees, at most one of each degree.

    The binomial tree B0 is one node; Bk is two copies of B(k-1), the root of one made the
    first child of the root of the other. So Bk has 2^k nodes and its root has k children.
    A heap of n values has a tree Bk exactly when bit k of n is 1. Every tree is heap-ordered:
    a parent is never larger than its children. The roots hang under the heap's head, in
    increasing degree, and each is labelled with its tree's name.
    """

    def __init__(self, t: Tracer, nodes: TracedNodes, label: str) -> None:
        self.t = t
        self.nodes = nodes
        self.label = label
        self.head = nodes.create(0, label)
        self.roots: list[TracedNode] = []
        self.size = 0

    def show_size(self) -> None:
        self.t.set(f"size of {self.label}", self.size)
        self.t.set("in binary", binary(self.size))

    def insert(self, key: int) -> None:
        """A new value is a heap of one node, B0: add it as binary numbers are added, carrying."""
        node = self.nodes.create(key)
        node.note("B0")
        self.union([node], None)
        self.size += 1
        self.show_size()

    def minimum(self) -> TracedNode | None:
        """The root with the smallest key: the minimum is always a root."""
        best = None
        best_key = 0
        for root in self.roots:
            key = root.value
            if best is None or key < best_key:
                best = root
                best_key = key
                self.nodes.pointer("min", best)
        return best

    def extract_min(self) -> int | None:
        """Remove the smallest root. Its children, youngest first, form a heap of their own: add it back."""
        if not self.roots:
            self.t.note("The heap is empty: nothing to extract")
            return None
        best = self.minimum()
        key = best.peek()
        self.t.set("extracted", key)
        self.roots.remove(best)
        self.head.set_children(self.roots)
        # The children of a Bk root are B(k-1), ..., B0: reversed, they are a heap in increasing degree.
        children = best.children()
        children.reverse()
        rest = self.nodes.create(0, "H'")
        best.set_children([])
        rest.set_children(children)
        for k, child in enumerate(children):
            child.note(f"B{k}")
        self.nodes.free(best)
        self.size -= 1
        self.union(children, rest)
        self.show_size()
        return key

    def union(self, others: list[TracedNode], other_head: TracedNode | None) -> None:
        """Take in the trees of another heap: merge the two root lists by degree, then link equal pairs."""
        merged: list[TracedNode] = []
        i = j = 0
        while i < len(self.roots) or j < len(others):
            if j == len(others) or (i < len(self.roots)
                                    and self.roots[i].child_count() <= others[j].child_count()):
                merged.append(self.roots[i])
                i += 1
            else:
                merged.append(others[j])
                j += 1
        self.roots = merged
        self.head.set_children(self.roots)
        if other_head is not None:
            self.nodes.free(other_head)

        # Now each degree occurs at most twice, or three times when a carry arrives. Walk the
        # list, and wherever two neighbours have the same degree, link them into one tree of
        # the next degree: that tree is the carry.
        i = 0
        while i + 1 < len(self.roots):
            x = self.roots[i]
            after = self.roots[i + 1]
            self.nodes.pointer("x", x)
            degree = x.child_count()
            if degree != after.child_count():
                i += 1  # a single tree of this degree: the bit is 1, no carry
            elif i + 2 < len(self.roots) and self.roots[i + 2].child_count() == degree:
                i += 1  # three of this degree: keep the first, link the other two
            else:
                x_key = x.value
                after_key = after.value
                if x_key <= after_key:
                    self.link(after, x)
                    self.roots.pop(i + 1)
                else:
                    self.link(x, after)
                    self.roots.pop(i)
                self.head.set_children(self.roots)
        self.nodes.drop("x")

    def link(self, child: TracedNode, root: TracedNode) -> None:
        """Two trees Bk become one B(k+1): the root with the larger key becomes the first child of the other."""
        degree = root.child_count()
        self.t.note(f"Two B{degree} trees: link them into one B{degree + 1}, with the smaller key on top")
        root.set_children([child] + root.children())
        child.note("")
        root.note(f"B{root.child_count()}")


def run(input: dict, t: Tracer) -> None:
    nodes = t.nodes("heap", "tree")
    two = "second" in input
    heap = BinomialHeap(t, nodes, "H1" if two else "H")
    for key in input["first"]:
        heap.insert(key)
    other = None
    if two:
        other = BinomialHeap(t, nodes, "H2")
        for key in input["second"]:
            other.insert(key)
    for operation in input["operations"]:
        if operation[0] == "insert":
            heap.insert(operation[1])
        elif operation[0] == "extract_min":
            heap.extract_min()
        elif operation[0] == "union" and other is not None:
            t.note(f"Union: {other.size} values join {heap.size}, as {binary(other.size)} + {binary(heap.size)} in binary")
            heap.union(other.roots, other.head)
            heap.size += other.size
            heap.show_size()
