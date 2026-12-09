"""A scapegoat tree: a binary search tree that rebuilds a whole subtree, perfectly balanced, when a key lands too deep."""

from algoviz import TracedNode, Tracer


def depth_limit(size: int) -> int:
    """The largest h with 1.5^h <= size: no key may be deeper than this. Worked in whole numbers, as 3^h <= size * 2^h."""
    h = 0
    threes = 1
    twos = 1
    while threes * 3 <= size * twos * 2:
        threes *= 3
        twos *= 2
        h += 1
    return h


class ScapegoatTree:
    """Keys in a binary search tree that stores nothing in its nodes but the keys.

    With alpha = 2/3, a node is unbalanced when one of its children holds more than 2/3 of
    the keys under it. Inserting walks down as in any search tree. If the new key ends deeper
    than log base 3/2 of the number of keys, some node on the way down must be unbalanced:
    walking back up and counting subtree sizes finds one, the scapegoat, and its whole
    subtree is rebuilt perfectly balanced. Laid out in order, the keys of the subtree fill
    the array below the tree; the middle one becomes the top and each half is rebuilt the
    same way.
    """

    def __init__(self, t: Tracer, capacity: int) -> None:
        self.t = t
        self.nodes = t.nodes("tree", layout="tree")
        self.order = t.array("keys", [0] * capacity)
        self.order.extent(0, capacity)
        self.capacity = capacity
        self.root: TracedNode | None = None
        self.size = 0

    def contains(self, key: int) -> bool:
        """Is the key in the tree? The search of any binary search tree."""
        cur = self.root
        found = False
        while cur is not None and not found:
            self.nodes.pointer("cur", cur)
            here = cur.value
            if key == here:
                found = True
            elif key < here:
                cur = cur.left
            else:
                cur = cur.right
        self.nodes.drop("cur")
        return found

    def insert(self, key: int) -> bool:
        """Add a key as a new leaf; if it is too deep, rebuild the subtree of a scapegoat above it. False if it was there."""
        if self.root is None:
            self.root = self.nodes.create(key)
            self.nodes.pointer("root", self.root)
            self.size = 1
            self.t.set("size", self.size)
            return True
        path: list[TracedNode] = []
        node = None
        cur = self.root
        while node is None:
            self.nodes.pointer("cur", cur)
            here = cur.value
            if key == here:
                self.nodes.drop("cur")
                return False
            path.append(cur)
            if key < here:
                if cur.left is None:
                    node = self.nodes.create(key)
                    cur.left = node
                cur = cur.left
            else:
                if cur.right is None:
                    node = self.nodes.create(key)
                    cur.right = node
                cur = cur.right
        self.nodes.drop("cur")
        self.size += 1
        depth = len(path)
        limit = depth_limit(self.size)
        self.t.set("size", self.size)
        self.t.set("depth", depth)
        self.t.set("depth limit", limit)
        if depth > limit:
            self.t.note(f"{key} is at depth {depth}, deeper than {limit}, the limit for {self.size} keys: find a scapegoat")
            self.find_scapegoat(node, path)
        return True

    def find_scapegoat(self, node: TracedNode, path: list[TracedNode]) -> None:
        """Walk up from the new node, counting subtree sizes, to the first node with a child of more than 2/3 of its size."""
        child = node
        child_size = 1
        k = len(path) - 1
        while k >= 0:
            parent = path[k]
            sibling = parent.right if parent.left is child else parent.left
            parent_size = child_size + self.count(sibling) + 1
            parent.note(f"n={parent_size}")
            if 3 * child_size > 2 * parent_size:
                self.t.note(f"{parent.peek()} is the scapegoat: {child_size} of the {parent_size} keys under it "
                            "are on one side, more than 2/3")
                parent.mark("pivot")
                above = path[k - 1] if k > 0 else None
                self.rebuild(parent, above, parent_size)
                for passed in path[k:]:
                    passed.note("")
                return
            child = parent
            child_size = parent_size
            k -= 1

    def count(self, node: TracedNode | None) -> int:
        """The number of keys in a subtree, untraced: a real scapegoat tree counts them by walking it."""
        if node is None:
            return 0
        return 1 + self.count(node.left) + self.count(node.right)

    def rebuild(self, top: TracedNode, above: TracedNode | None, size: int) -> None:
        """Take the subtree under `top` apart into a row of keys in order, then build it again, perfectly balanced."""
        on_left = above is not None and above.left is top
        if above is not None:
            if on_left:
                above.left = None
            else:
                above.right = None
        flat: list[TracedNode] = []
        self.flatten(top, flat)
        new_top = self.build(flat, 0, size - 1)
        self.order.range("part", 1, 0)
        top.mark("idle")
        if above is None:
            self.root = new_top
            self.nodes.pointer("root", self.root)
        elif on_left:
            above.left = new_top
        else:
            above.right = new_top
        self.order.extent(0, self.capacity)

    def flatten(self, node: TracedNode, flat: list[TracedNode]) -> None:
        """An in-order walk that writes each key into the array and unlinks its node."""
        left = node.left
        right = node.right
        if left is not None:
            node.left = None
            self.flatten(left, flat)
        self.order.set(len(flat), node.peek())
        flat.append(node)
        if right is not None:
            node.right = None
            self.flatten(right, flat)

    def build(self, flat: list[TracedNode], lo: int, hi: int) -> TracedNode | None:
        """The middle key of flat[lo..hi] on top, and each half built the same way below it."""
        if lo > hi:
            return None
        self.order.range("part", lo, hi)
        mid = (lo + hi) // 2
        node = flat[mid]
        left = self.build(flat, lo, mid - 1)
        if left is not None:
            node.left = left
        right = self.build(flat, mid + 1, hi)
        if right is not None:
            node.right = right
        return node

    def height(self) -> int:
        """The number of levels, untraced."""
        def measure(node: TracedNode | None) -> int:
            return 0 if node is None else 1 + max(measure(node.left), measure(node.right))
        return measure(self.root)

    def to_list(self) -> list[int]:
        """The keys in increasing order, untraced."""
        keys = []
        stack = []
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
    t.legend("pivot", "Scapegoat")
    inserts = sum(1 for name, _ in input["operations"] if name == "insert")
    tree = ScapegoatTree(t, max(1, inserts))
    for name, key in input["operations"]:
        if name == "insert":
            tree.insert(key)
        elif name == "contains":
            tree.contains(key)
