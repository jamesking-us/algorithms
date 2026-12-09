"""A skew heap: a self-adjusting min-heap that merges along right spines and always swaps children."""

from algoviz import TracedNode, TracedNodes, Tracer


class SkewHeap:
    """A min-heap of integers as a heap-ordered binary tree, with no balance information at all.

    Merge walks down the right spines of the two heaps, as a leftist heap does, but instead of
    checking which side is shorter it swaps the children of every node on the way. A long
    right spine can appear, but merging along it swaps it over to the left, so a run of
    operations costs O(log n) each on average. On screen, each right subtree is cut off while
    it is merged, so the heaps waiting to be merged stand apart.
    """

    def __init__(self, t: Tracer, nodes: TracedNodes, name: str, pointer: str) -> None:
        self.t = t
        self.nodes = nodes
        self.name = name  # for the numbers shown
        self.pointer = pointer  # for the tag on its root
        self.root: TracedNode | None = None
        self.size = 0

    def merge(self, a: TracedNode | None, b: TracedNode | None) -> TracedNode | None:
        """Merge two heaps: the smaller root stays on top, its right subtree merges with the other heap, and the children swap."""
        if a is None:
            return b
        if b is None:
            return a
        self.t.enter("merge", a=a.peek(), b=b.peek())
        a_key = a.value
        b_key = b.value
        if b_key < a_key:
            a, b = b, a  # a is the root with the smaller key
        rest = a.right
        if rest is not None:
            a.right = None  # cut the right subtree off: it merges with b
        merged = self.merge(rest, b)
        left = a.left
        a.left = merged  # swap the children: the merged heap goes on the left,
        if left is not None:
            a.right = left  # and the old left subtree moves right
        self.t.exit()
        return a

    def insert(self, key: int) -> None:
        """A new key is a heap of one node: merge it in."""
        node = self.nodes.create(key)
        self.root = self.merge(self.root, node)
        self.size += 1
        self.show()

    def extract_min(self) -> int | None:
        """Remove the root, the smallest key, and merge its two subtrees."""
        if self.root is None:
            self.t.note("The heap is empty: nothing to extract")
            return None
        top = self.root
        key = top.peek()
        self.t.set("extracted", key)
        left = top.left
        right = top.right
        self.nodes.free(top)
        self.root = self.merge(left, right)
        self.size -= 1
        self.show()
        return key

    def union(self, other: "SkewHeap") -> None:
        """Take in every key of another heap, with one merge."""
        self.t.note(f"Merge the two heaps, {self.size} and {other.size} keys, along their right spines")
        self.nodes.drop(other.pointer)
        self.root = self.merge(self.root, other.root)
        self.size += other.size
        other.root = None
        other.size = 0
        self.t.set(f"size of {other.name}", None)
        self.t.set(f"right spine of {other.name}", None)
        self.show()

    def show(self) -> None:
        """Point at the root, and show the size and the length of the right spine."""
        self.nodes.pointer(self.pointer, self.root)
        spine = 0
        node = self.root
        while node is not None:
            spine += 1
            node = node.right
        self.t.set(f"size of {self.name}", self.size)
        self.t.set(f"right spine of {self.name}", spine)


def run(input: dict, t: Tracer) -> None:
    nodes = t.nodes("heap", "tree")
    two = "second" in input
    heap = SkewHeap(t, nodes, "H1" if two else "H", "root")
    for key in input["first"]:
        heap.insert(key)
    other = SkewHeap(t, nodes, "H2", "H2")
    for key in input.get("second", []):
        other.insert(key)
    for operation in input["operations"]:
        if operation[0] == "insert":
            heap.insert(operation[1])
        elif operation[0] == "extract_min":
            heap.extract_min()
        elif operation[0] == "union" and two:
            heap.union(other)
