"""A splay tree: a binary search tree that rotates every key it touches up to the root."""

from algoviz import TracedNode, Tracer


class SplayTree:
    """Keys in a binary search tree with no balance information at all.

    Every operation ends by splaying: the node it reached is rotated to the root, two levels
    at a time. Keys used recently are therefore near the top, and a long path gets about
    half as long each time it is walked.
    """

    def __init__(self, t: Tracer) -> None:
        self.t = t
        self.nodes = t.nodes("tree", layout="tree")
        self.root: TracedNode | None = None

    def contains(self, key: int) -> bool:
        """Is the key in the tree? Either way, the last node on the walk becomes the root."""
        if self.root is None:
            return False
        path = self.descend(key)
        found = path[-1].peek() == key
        if not found:
            self.t.note(f"{key} is not in the tree: splay the last node on the way, {path[-1].peek()}")
        self.splay(path)
        return found

    def insert(self, key: int) -> bool:
        """Add a key as a leaf and splay it to the root. Returns False if it was already there."""
        if self.root is None:
            self.root = self.nodes.create(key)
            self.nodes.pointer("root", self.root)
            return True
        path = self.descend(key)
        last = path[-1]
        added = last.peek() != key
        if added:
            node = self.nodes.create(key)
            if key < last.peek():
                last.left = node
            else:
                last.right = node
            path.append(node)
            self.nodes.pointer("cur", node)
        self.splay(path)
        return added

    def remove(self, key: int) -> bool:
        """Splay the key to the root, cut the root out and join its two subtrees. False if it was not there."""
        if self.root is None:
            return False
        path = self.descend(key)
        found = path[-1].peek() == key
        if not found:
            self.t.note(f"{key} is not in the tree: splay the last node on the way, {path[-1].peek()}")
        self.splay(path)
        if not found:
            return False
        old = self.root
        if old.left is None:
            self.t.note(f"Remove the root {key}: nothing is smaller, so its right subtree is the whole tree")
            self.root = old.right
        else:
            self.t.note(f"Remove the root {key}: splay the largest smaller key to the top of the left subtree, "
                        "then hang the right subtree from it")
            path = [old]
            cur = old.left
            while cur is not None:
                self.nodes.pointer("cur", cur)
                path.append(cur)
                cur = cur.right
            self.splay(path, keep=1)
            top = old.left  # the largest key on the left: it has no right child
            if old.right is not None:
                top.right = old.right
            self.root = top
        self.nodes.pointer("root", self.root)
        self.nodes.free(old)
        return True

    def descend(self, key: int) -> list[TracedNode]:
        """Walk down towards the key. The path ends at its node, or at the last node before the walk fell off."""
        path: list[TracedNode] = []
        cur = self.root
        while cur is not None:
            self.nodes.pointer("cur", cur)
            path.append(cur)
            here = cur.value
            if key == here:
                break
            cur = cur.left if key < here else cur.right
        self.t.set("depth", len(path) - 1)
        return path

    def splay(self, path: list[TracedNode], keep: int = 0) -> None:
        """Rotate the last node of the path up until only the first `keep` nodes of the path are above it."""
        node = path.pop()
        while len(path) > keep:
            parent = path.pop()
            if len(path) == keep:
                side = "right" if parent.left is node else "left"
                self.t.note(f"Zig: {node.peek()} is one level below the top: a single rotation, {side} at {parent.peek()}")
                self.rotate_up(node, parent, path[-1] if path else None)
                break
            grand = path.pop()
            above = path[-1] if path else None
            node_is_left = parent.left is node
            parent_is_left = grand.left is parent
            if node_is_left == parent_is_left:
                side = "right" if node_is_left else "left"
                self.t.note(f"Zig-zig: {node.peek()} and its parent {parent.peek()} are both {'left' if node_is_left else 'right'} "
                            f"children: rotate {side} at {grand.peek()}, then {side} at {parent.peek()}")
                self.rotate_up(parent, grand, above)
                self.rotate_up(node, parent, above)
            else:
                first = "right" if node_is_left else "left"
                second = "left" if node_is_left else "right"
                self.t.note(f"Zig-zag: {node.peek()} is a {'left' if node_is_left else 'right'} child and its parent "
                            f"{parent.peek()} a {'left' if parent_is_left else 'right'} child: "
                            f"rotate {first} at {parent.peek()}, then {second} at {grand.peek()}")
                self.rotate_up(node, parent, grand)
                self.rotate_up(node, grand, above)
        self.nodes.drop("cur")

    def rotate_up(self, node: TracedNode, parent: TracedNode, above: TracedNode | None) -> None:
        """Rotate `node` over its parent, then hang it where the parent was: under `above`, or as the root."""
        if parent.left is node:
            parent.left = node.right  # the keys between the two change sides
            node.right = parent
        else:
            parent.right = node.left  # the keys between the two change sides
            node.left = parent
        if above is None:
            self.root = node
            self.nodes.pointer("root", self.root)
        elif above.left is parent:
            above.left = node
        else:
            above.right = node

    def height(self) -> int:
        """The number of levels in the tree, untraced."""
        tallest = 0
        stack = [(self.root, 1)] if self.root is not None else []
        while stack:
            node, level = stack.pop()
            tallest = max(tallest, level)
            for child in (node.left, node.right):
                if child is not None:
                    stack.append((child, level + 1))
        return tallest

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
    tree = SplayTree(t)
    for name, key in input["operations"]:
        if name == "insert":
            tree.insert(key)
        elif name == "contains":
            tree.contains(key)
        elif name == "remove":
            tree.remove(key)
        t.set("height", tree.height())
