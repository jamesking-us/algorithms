"""An AA tree: a balanced binary search tree that keeps a level in each node and repairs it with skew and split."""

from algoviz import TracedNode, Tracer


class AATree:
    """Keys in a binary search tree that obeys Andersson's level rules.

    1. A leaf has level 1.
    2. A left child has a level one less than its parent's.
    3. A right child has the same level as its parent or one less; a right grandchild has a
       smaller level than its grandparent.
    4. A node above level 1 has two children.

    A right child on its parent's level is a horizontal link: the two nodes together are a
    3-node of a 2-3 tree. Drawn red, such children make the tree a red-black tree in which
    only right children may be red.
    """

    def __init__(self, t: Tracer) -> None:
        self.t = t
        self.nodes = t.nodes("tree", layout="tree")
        self.root: TracedNode | None = None
        self.level: list[int] = []  # the level of each node, by node id
        self.red: list[bool] = []  # how each node is painted, by node id

    def level_of(self, node: TracedNode | None) -> int:
        """An empty place is level 0."""
        return 0 if node is None else self.level[node.id]

    def insert(self, key: int) -> bool:
        """Add a key as a new leaf, then skew and split every node on the way back up. False if it was there."""
        count = len(self.level)
        top = self.insert_at(self.root, key)
        self.nodes.drop("cur")
        if top is not self.root:
            self.root = top
            self.nodes.pointer("root", self.root)
        self.paint(self.root, 0)
        return len(self.level) > count

    def insert_at(self, node: TracedNode | None, key: int) -> TracedNode:
        """Insert into the subtree under `node`, and return the node now at the top of that subtree."""
        if node is None:
            return self.create(key)
        self.nodes.pointer("cur", node)
        here = node.value
        if key == here:
            return node
        if key < here:
            child = self.insert_at(node.left, key)
            if child is not node.left:
                node.left = child
        else:
            child = self.insert_at(node.right, key)
            if child is not node.right:
                node.right = child
        self.nodes.pointer("cur", node)
        node = self.skew(node)
        node = self.split(node)
        return node

    def skew(self, node: TracedNode) -> TracedNode:
        """A left child on its parent's level is a horizontal link pointing the wrong way: rotate right."""
        left = node.left
        if left is None or self.level_of(left) != self.level_of(node):
            return node
        self.t.note(f"Skew: {left.peek()} is a left child on the level of {node.peek()}: rotate right")
        node.left = left.right
        left.right = node
        return left

    def split(self, node: TracedNode) -> TracedNode:
        """Two horizontal links in a row make a 4-node: rotate left and lift the middle node a level."""
        right = node.right
        if right is None or self.level_of(right.right) != self.level_of(node):
            return node
        self.t.note(f"Split: {node.peek()}, {right.peek()} and {right.right.peek()} are on one level: "
                    f"rotate left and lift {right.peek()}")
        node.right = right.left
        right.left = node
        self.level[right.id] += 1
        right.note(f"L{self.level[right.id]}")
        return right

    def contains(self, key: int) -> bool:
        """Is the key in the tree? The search of any binary search tree; levels play no part."""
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

    def create(self, key: int) -> TracedNode:
        """A new leaf, on level 1 like the leaf above it: a horizontal link, so it starts red."""
        node = self.nodes.create(key)
        self.level.append(1)
        self.red.append(True)
        node.note("L1")
        node.colour("red")
        return node

    def paint(self, node: TracedNode | None, above: int) -> None:
        """Paint red each node on the level of its parent, and black every other, where that has changed."""
        if node is None:
            return
        red = self.level[node.id] == above
        if red != self.red[node.id]:
            self.red[node.id] = red
            node.colour("red" if red else "black")
        self.paint(node.left, self.level[node.id])
        self.paint(node.right, self.level[node.id])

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
    tree = AATree(t)
    for name, key in input["operations"]:
        if name == "insert":
            tree.insert(key)
        elif name == "contains":
            tree.contains(key)
