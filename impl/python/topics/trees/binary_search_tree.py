"""A binary search tree: smaller keys to the left of every node, larger keys to the right."""

from algoviz import TracedNode, Tracer


class BinarySearchTree:
    def __init__(self, t: Tracer) -> None:
        self.nodes = t.nodes("tree", layout="tree")
        self.root: TracedNode | None = None

    def insert(self, key: int) -> bool:
        """Add a key. Returns False if it was already there."""
        if self.root is None:
            self.root = self.nodes.create(key)
            self.nodes.pointer("root", self.root)
            return True
        cur = self.root
        while True:
            self.nodes.pointer("cur", cur)
            here = cur.value
            if key == here:
                self.nodes.drop("cur")
                return False
            if key < here:
                if cur.left is None:
                    cur.left = self.nodes.create(key)
                    break
                cur = cur.left
            else:
                if cur.right is None:
                    cur.right = self.nodes.create(key)
                    break
                cur = cur.right
        self.nodes.drop("cur")
        return True

    def contains(self, key: int) -> bool:
        """Is the key in the tree? Each comparison discards one whole subtree."""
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

    def remove(self, key: int) -> bool:
        """Remove a key. Returns False if it was not there."""
        parent = None
        cur = self.root
        while cur is not None:
            self.nodes.pointer("cur", cur)
            here = cur.value
            if key == here:
                break
            parent = cur
            cur = cur.left if key < here else cur.right
        if cur is None:
            self.nodes.drop("cur")
            return False

        if cur.left is not None and cur.right is not None:
            # Two children: copy up the next larger key, then remove the node it came from.
            parent = cur
            successor = cur.right
            self.nodes.pointer("successor", successor)
            while successor.left is not None:
                parent = successor
                successor = successor.left
                self.nodes.pointer("successor", successor)
            moved = successor.value
            cur.value = moved
            cur = successor
            self.nodes.drop("successor")
            self.nodes.pointer("cur", cur)

        # Now cur has at most one child, which takes its place.
        child = cur.left if cur.left is not None else cur.right
        if parent is None:
            self.root = child
            self.nodes.pointer("root", self.root)
        elif parent.left is cur:
            parent.left = child
        else:
            parent.right = child
        self.nodes.drop("cur")
        self.nodes.free(cur)
        return True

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
    tree = BinarySearchTree(t)
    for name, key in input["operations"]:
        if name == "insert":
            tree.insert(key)
        elif name == "contains":
            tree.contains(key)
        elif name == "remove":
            tree.remove(key)
