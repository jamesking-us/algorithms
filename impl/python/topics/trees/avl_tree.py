"""An AVL tree: a binary search tree that rotates after every insert to stay balanced."""

from algoviz import TracedNode, Tracer


class AvlTree:
    def __init__(self, t: Tracer) -> None:
        self.t = t
        self.nodes = t.nodes("tree", layout="tree")
        self.root: TracedNode | None = None
        self.heights: list[int] = []  # levels in the subtree under each node, by node id

    def insert(self, key: int) -> bool:
        """Add a key and restore the balance. Returns False if it was already there."""
        if self.root is None:
            self.root = self.create(key)
            self.nodes.pointer("root", self.root)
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
                    break
                cur = cur.left
            else:
                if cur.right is None:
                    cur.right = self.create(key)
                    break
                cur = cur.right
        self.nodes.drop("cur")

        # Walk back up the path: only these nodes have a subtree that grew.
        while path:
            node = path.pop()
            top = self.rebalance(node)
            if top is not node:
                # A rotation put another node on top of this subtree: tell whoever points to it.
                if not path:
                    self.root = top
                    self.nodes.pointer("root", self.root)
                elif path[-1].left is node:
                    path[-1].left = top
                else:
                    path[-1].right = top
                node.mark("idle")
        return True

    def rebalance(self, node: TracedNode) -> TracedNode:
        """Rotate if one side of `node` is two levels taller. Returns the top of the subtree."""
        self.update_height(node)
        balance = self.height(node.left) - self.height(node.right)
        if balance > 1:
            node.mark("active")
            child = node.left
            if self.height(child.left) >= self.height(child.right):
                self.t.note(f"Left-left case: rotate right at {node.peek()}")
            else:
                self.t.note(f"Left-right case: rotate left at {child.peek()}, then right at {node.peek()}")
                child = self.rotate_left(child)
                node.left = child
            return self.rotate_right(node)
        if balance < -1:
            node.mark("active")
            child = node.right
            if self.height(child.right) >= self.height(child.left):
                self.t.note(f"Right-right case: rotate left at {node.peek()}")
            else:
                self.t.note(f"Right-left case: rotate right at {child.peek()}, then left at {node.peek()}")
                child = self.rotate_right(child)
                node.right = child
            return self.rotate_left(node)
        return node

    def rotate_right(self, node: TracedNode) -> TracedNode:
        """Lift the left child above `node`. The caller links the returned node in its place."""
        pivot = node.left
        node.left = pivot.right  # the keys between the two change sides
        pivot.right = node
        self.update_height(node)
        self.update_height(pivot)
        return pivot

    def rotate_left(self, node: TracedNode) -> TracedNode:
        """Lift the right child above `node`. The caller links the returned node in its place."""
        pivot = node.right
        node.right = pivot.left  # the keys between the two change sides
        pivot.left = node
        self.update_height(node)
        self.update_height(pivot)
        return pivot

    def contains(self, key: int) -> bool:
        """Is the key in the tree? The same search as in any binary search tree."""
        if self.root is None:
            return False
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
        """A new leaf. Its subtree is one level tall."""
        self.heights.append(1)
        node = self.nodes.create(key)
        node.note("h=1")
        return node

    def height(self, node: TracedNode | None) -> int:
        """The number of levels in the subtree under `node`; 0 for an empty subtree."""
        return 0 if node is None else self.heights[node.id]

    def update_height(self, node: TracedNode) -> None:
        height = 1 + max(self.height(node.left), self.height(node.right))
        if height != self.heights[node.id]:
            self.heights[node.id] = height
            node.note(f"h={height}")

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
    tree = AvlTree(t)
    for name, key in input["operations"]:
        if name == "insert":
            tree.insert(key)
        elif name == "contains":
            tree.contains(key)
