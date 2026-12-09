"""A leftist heap: a min-heap as a binary tree whose right spine is kept short, so that two heaps merge quickly."""

from algoviz import TracedNode, TracedNodes, Tracer


class LeftistHeap:
    """A min-heap of integers as a heap-ordered binary tree that leans to the left.

    The null path length of a node, npl, is the number of links on the shortest path from it
    down to an empty place: 0 for a node with an empty side, and -1 for the empty tree itself.
    In a leftist heap no node's left child has a smaller npl than its right child. So the
    right spine is a shortest way down, and it has at most log2(n + 1) nodes. Every operation
    is a merge, and a merge walks down the two right spines only. On screen, each right
    subtree is cut off while it is merged, so the heaps waiting to be merged stand apart.
    """

    def __init__(self, t: Tracer, nodes: TracedNodes, npl: list[int], name: str, pointer: str) -> None:
        self.t = t
        self.nodes = nodes
        self.npl = npl  # the null path length of each node, by node number, shared by heaps that may merge
        self.name = name  # for the numbers shown
        self.pointer = pointer  # for the tag on its root
        self.root: TracedNode | None = None
        self.size = 0

    def null_path_length(self, node: TracedNode | None) -> int:
        return -1 if node is None else self.npl[node.id]

    def merge(self, a: TracedNode | None, b: TracedNode | None) -> TracedNode | None:
        """Merge two heaps: the smaller root stays on top and its right subtree merges with the other heap."""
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
            a.right = None  # cut the right subtree off: it merges with b, and the result hangs here
        merged = self.merge(rest, b)
        if self.null_path_length(a.left) < self.null_path_length(merged):
            self.t.note(f"Under {a.peek()} the merged heap has the larger npl: it goes on the left, "
                        "and the left child moves right")
            left = a.left
            a.left = merged
            if left is not None:
                a.right = left
        else:
            a.right = merged
        npl = self.null_path_length(a.right) + 1
        if npl != self.npl[a.id]:
            self.npl[a.id] = npl
            a.note(f"npl={npl}")
        self.t.exit()
        return a

    def insert(self, key: int) -> None:
        """A new key is a heap of one node: merge it in."""
        node = self.nodes.create(key)
        self.npl.append(0)
        node.note("npl=0")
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

    def union(self, other: "LeftistHeap") -> None:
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

    def to_list(self) -> list[int]:
        """The keys in the order of a walk from the root, untraced."""
        keys = []
        stack = [self.root]
        while stack:
            node = stack.pop()
            if node is not None:
                keys.append(node.peek())
                stack.append(node.right)
                stack.append(node.left)
        return keys


def run(input: dict, t: Tracer) -> None:
    nodes = t.nodes("heap", "tree")
    two = "second" in input
    npl: list[int] = []
    heap = LeftistHeap(t, nodes, npl, "H1" if two else "H", "root")
    for key in input["first"]:
        heap.insert(key)
    other = LeftistHeap(t, nodes, npl, "H2", "H2")
    for key in input.get("second", []):
        other.insert(key)
    for operation in input["operations"]:
        if operation[0] == "insert":
            heap.insert(operation[1])
        elif operation[0] == "extract_min":
            heap.extract_min()
        elif operation[0] == "union" and two:
            heap.union(other)
