"""A red-black tree: a binary search tree kept balanced by colouring nodes and a few rotations."""

from algoviz import TracedNode, Tracer

RED = "red"
BLACK = "black"


class RedBlackTree:
    """Keys in a binary search tree that obeys the red-black rules.

    1. Every node is red or black, and the root is black.
    2. A red node never has a red child.
    3. Every path from the root down to an empty place passes the same number of black nodes.
    """

    def __init__(self, t: Tracer) -> None:
        self.t = t
        self.nodes = t.nodes("tree", layout="tree")
        self.root: TracedNode | None = None
        self.red: list[bool] = []  # the colour of each node, by node id

    def insert(self, key: int) -> bool:
        """Add a key and repair the colours. Returns False if it was already there."""
        if self.root is None:
            self.root = self.create(key)
            self.nodes.pointer("root", self.root)
            self.paint(self.root, BLACK)
            return True
        # Walk down as in any binary search tree, remembering the path.
        path: list[TracedNode] = []
        cur = self.root
        while True:
            self.nodes.pointer("cur", cur)
            here = cur.value
            if key == here:
                self.nodes.drop("cur")
                return False
            path.append(cur)
            if key < here:
                if cur.left is None:
                    cur.left = self.create(key)
                    node = cur.left
                    break
                cur = cur.left
            else:
                if cur.right is None:
                    cur.right = self.create(key)
                    node = cur.right
                    break
                cur = cur.right
        self.nodes.drop("cur")
        self.repair(node, path)
        return True

    def repair(self, node: TracedNode, path: list[TracedNode]) -> None:
        """`node` is red. While its parent is red too, push the problem up or rotate it away."""
        while path and self.is_red(path[-1]):
            parent = path.pop()
            grandparent = path.pop()  # exists and is black: a red parent is never the root
            on_left = grandparent.left is parent
            uncle = grandparent.right if on_left else grandparent.left
            if self.is_red(uncle):
                self.t.note(
                    f"{node.peek()} and its parent {parent.peek()} are both red, and the uncle {uncle.peek()} is red: "
                    "recolour and move up"
                )
                self.paint(parent, BLACK)
                self.paint(uncle, BLACK)
                self.paint(grandparent, RED)
                node = grandparent
                continue
            if on_left:
                if parent.right is node:
                    self.t.note(
                        f"{node.peek()} and its parent {parent.peek()} are both red, the uncle is black, "
                        f"and {node.peek()} is on the inside: rotate left at {parent.peek()} first"
                    )
                    grandparent.left = self.rotate_left(parent)
                    parent = node
                self.t.note(f"Rotate right at {grandparent.peek()} and swap the colours of {parent.peek()} and {grandparent.peek()}")
                top = self.rotate_right(grandparent)
            else:
                if parent.left is node:
                    self.t.note(
                        f"{node.peek()} and its parent {parent.peek()} are both red, the uncle is black, "
                        f"and {node.peek()} is on the inside: rotate right at {parent.peek()} first"
                    )
                    grandparent.right = self.rotate_right(parent)
                    parent = node
                self.t.note(f"Rotate left at {grandparent.peek()} and swap the colours of {parent.peek()} and {grandparent.peek()}")
                top = self.rotate_left(grandparent)
            # A rotation put another node on top of this subtree: tell whoever points to it.
            if not path:
                self.root = top
                self.nodes.pointer("root", self.root)
            elif path[-1].left is grandparent:
                path[-1].left = top
            else:
                path[-1].right = top
            self.paint(parent, BLACK)
            self.paint(grandparent, RED)
            return
        if not path and self.is_red(node):
            self.t.note(f"{node.peek()} is the root: colour it black")
            self.paint(node, BLACK)

    def rotate_right(self, node: TracedNode) -> TracedNode:
        """Lift the left child above `node`. The caller links the returned node in its place."""
        pivot = node.left
        node.left = pivot.right  # the keys between the two change sides
        pivot.right = node
        return pivot

    def rotate_left(self, node: TracedNode) -> TracedNode:
        """Lift the right child above `node`. The caller links the returned node in its place."""
        pivot = node.right
        node.right = pivot.left  # the keys between the two change sides
        pivot.left = node
        return pivot

    def contains(self, key: int) -> bool:
        """Is the key in the tree? The same search as in any binary search tree; colours play no part."""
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
        """A new leaf. It is red, which leaves the count of black nodes on every path as it was."""
        self.red.append(True)
        node = self.nodes.create(key)
        node.colour(RED)
        return node

    def is_red(self, node: TracedNode | None) -> bool:
        """An empty place counts as black."""
        return node is not None and self.red[node.id]

    def paint(self, node: TracedNode, colour: str) -> None:
        self.red[node.id] = colour == RED
        node.colour(colour)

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
    tree = RedBlackTree(t)
    for name, key in input["operations"]:
        if name == "insert":
            tree.insert(key)
        elif name == "contains":
            tree.contains(key)
