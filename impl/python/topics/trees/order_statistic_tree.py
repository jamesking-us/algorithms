"""An order statistic tree: a binary search tree in which every node knows the size of its subtree, so the k-th smallest key and the rank of a key are each one walk down."""

from algoviz import TracedNode, Tracer


class OrderStatisticTree:
    """Distinct integer keys in a binary search tree (not rebalanced), each node augmented with its subtree size.

    size(node) = size(node.left) + 1 + size(node.right), shown beside each node as s=.
    The keys smaller than a node's key within its subtree are exactly those in its left
    subtree, so size(node.left) says where the node's key stands among them.
    """

    def __init__(self, t: Tracer) -> None:
        self.t = t
        self.nodes = t.nodes("tree", layout="tree")
        self.root: TracedNode | None = None
        self.sizes: list[int] = []  # the subtree size of each node, by node id
        self.marked: list[TracedNode] = []  # nodes the last operation marked
        t.legend("visited", "Counted as smaller")
        t.legend("rejected", "Larger")

    def size(self, node: TracedNode | None) -> int:
        return 0 if node is None else self.sizes[node.id]

    def set_size(self, node: TracedNode, size: int) -> None:
        self.sizes[node.id] = size
        node.note(f"s={size}")

    def insert(self, key: int) -> bool:
        """Add a key as a new leaf, then add one to the size of every node above it. False if it was there."""
        self._clear_marks()
        if self.root is None:
            self.root = self._create(key)
            self.nodes.pointer("root", self.root)
            return True
        path: list[TracedNode] = []
        cur = self.root
        while cur is not None:
            self.nodes.pointer("cur", cur)
            here = cur.value
            if key == here:
                self.t.note(f"{key} is already stored: nothing changes")
                self.nodes.drop("cur")
                return False
            path.append(cur)
            cur = cur.left if key < here else cur.right
        node = self._create(key)
        if key < path[-1].peek():
            path[-1].left = node
        else:
            path[-1].right = node
        self.nodes.pointer("cur", node)
        # Each node on the path now has one more key below it.
        for above in reversed(path):
            self.nodes.pointer("cur", above)
            self.set_size(above, self.size(above) + 1)
        self.nodes.drop("cur")
        return True

    def select(self, k: int) -> int | None:
        """The k-th smallest key, counting from 1, or None if there are fewer than k keys."""
        self._clear_marks()
        if k < 1 or k > self.size(self.root):
            self.t.note(f"There are {self.size(self.root)} keys: no key is number {k}")
            return None
        self.t.set("k", k)
        cur = self.root
        while True:
            self.nodes.pointer("cur", cur)
            smaller = self.size(cur.left)  # keys below cur that are smaller than cur's key
            if k <= smaller:
                self._mark(cur, "rejected")  # this key and all to its right are too large
                cur = cur.left
            elif k == smaller + 1:
                break
            else:
                if cur.left is not None:
                    self._mark(cur.left, "visited")
                self._mark(cur, "visited")
                k -= smaller + 1  # skip this node and its left subtree
                self.t.set("k", k)
                cur = cur.right
        key = cur.value
        self._mark(cur, "path")
        self.nodes.drop("cur")
        return key

    def rank(self, key: int) -> int:
        """The key's position in sorted order, counting from 1: one more than the number of smaller keys stored."""
        self._clear_marks()
        smaller = 0
        self.t.set("smaller", smaller)
        found = False
        cur = self.root
        while cur is not None and not found:
            self.nodes.pointer("cur", cur)
            here = cur.value
            if key < here:
                self._mark(cur, "rejected")
                cur = cur.left
            else:
                if cur.left is not None:
                    self._mark(cur.left, "visited")
                smaller += self.size(cur.left)  # the whole left subtree is smaller
                if key == here:
                    self._mark(cur, "path")
                    found = True
                else:
                    self._mark(cur, "visited")
                    smaller += 1
                    cur = cur.right
                self.t.set("smaller", smaller)
        if self.root is not None:
            self.nodes.drop("cur")
        if found:
            self.t.note(f"{key} is number {smaller + 1} in sorted order")
        else:
            self.t.note(f"{key} is not stored. {smaller} keys are smaller, so it would be number {smaller + 1}")
        return smaller + 1

    def _create(self, key: int) -> TracedNode:
        node = self.nodes.create(key)
        self.sizes.append(1)
        node.note("s=1")
        return node

    def _mark(self, node: TracedNode, state: str) -> None:
        node.mark(state)
        self.marked.append(node)

    def _clear_marks(self) -> None:
        for node in self.marked:
            node.mark("idle")
        self.marked = []

    def to_list(self) -> list[int]:
        """The keys in increasing order, untraced."""
        keys: list[int] = []
        stack: list[TracedNode] = []
        node = self.root
        while stack or node is not None:
            while node is not None:
                stack.append(node)
                node = node.left
            node = stack.pop()
            keys.append(node.peek())
            node = node.right
        return keys


def run(input: dict, t: Tracer) -> None:
    tree = OrderStatisticTree(t)
    for name, argument in input["operations"]:
        if name == "insert":
            tree.insert(argument)
        elif name == "select":
            tree.select(argument)
        elif name == "rank":
            tree.rank(argument)
