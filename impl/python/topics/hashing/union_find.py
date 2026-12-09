"""Disjoint sets (union-find): a forest in which each tree is one set, named by its root."""

from algoviz import Tracer


class UnionFind:
    def __init__(self, t: Tracer, count: int, by_size: bool = True, compress: bool = True) -> None:
        """Elements 0..count-1, each alone in its own set. The flags switch the optimisations."""
        self.t = t
        self.nodes = t.nodes("sets", layout="tree")
        self.by_size = by_size
        self.compress = compress
        self.elements = [self.nodes.create(x) for x in range(count)]
        self.sizes = [1] * count  # elements in the tree under each root; stale for other nodes

    def find(self, x: int) -> int:
        """The root of the tree that holds x. Two elements are in one set if their roots match."""
        cur = self.elements[x]
        self.nodes.pointer("cur", cur)
        while cur.parent is not None:
            cur = cur.parent
            self.nodes.pointer("cur", cur)
        root = cur
        if self.compress:
            # Path compression: point every node that was passed straight at the root.
            node = self.elements[x]
            while node is not root and node.parent is not root:
                above = node.parent
                node.parent = root
                node = above
        self.nodes.drop("cur")
        return root.peek()

    def union(self, a: int, b: int) -> bool:
        """Merge the sets that hold a and b. Returns False if they were already one set."""
        root_a = self.find(a)
        root_b = self.find(b)
        if root_a == root_b:
            self.t.note(f"{a} and {b} have the same root: they are already in one set")
            return False
        small, large = root_a, root_b  # without union by size, a's tree always goes under b's
        if self.by_size:
            if self.sizes[root_a] > self.sizes[root_b]:
                small, large = root_b, root_a
            self.t.note(f"Union by size: root {small} (size {self.sizes[small]}) goes under root {large} (size {self.sizes[large]})")
        self.elements[small].parent = self.elements[large]
        self.sizes[large] += self.sizes[small]
        return True

    def parents(self) -> list[int | None]:
        """Each element's parent, or None for a root, untraced."""
        return [None if node.parent is None else node.parent.peek() for node in self.elements]

    def size_of(self, root: int) -> int:
        """The number of elements in the tree under a root, untraced."""
        return self.sizes[root]


def run(input: dict, t: Tracer) -> None:
    sets = UnionFind(t, input["size"], input["union_by_size"], input["path_compression"])
    for operation in input["operations"]:
        if operation[0] == "union":
            t.note(f"Union {operation[1]} and {operation[2]}")
            sets.union(operation[1], operation[2])
        elif operation[0] == "find":
            t.note(f"Find {operation[1]}")
            sets.find(operation[1])
