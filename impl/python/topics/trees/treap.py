"""A treap: a binary search tree by key that is at the same time a heap by random priority."""

from algoviz import Prng, TracedNode, Tracer

PRIORITY_BOUND = 100  # priorities are drawn below this: small enough to read beside a node


class Treap:
    """Keys in a binary search tree in which every node also has a random priority.

    Two orders hold at once. By key it is a search tree: smaller keys to the left, larger
    to the right. By priority it is a heap: no node has a higher priority than its parent.
    The keys and priorities together fix the shape, whatever order the keys arrive in.
    """

    def __init__(self, t: Tracer, prng: Prng) -> None:
        self.t = t
        self.prng = prng
        self.nodes = t.nodes("tree", layout="tree")
        self.root: TracedNode | None = None
        self.priorities: list[int] = []  # the priority of each node, by node id

    def insert(self, key: int) -> bool:
        """Add a key as a leaf, then rotate it up while it outranks its parent. False if it was there."""
        if self.root is None:
            self.root = self.create(key)
            self.nodes.pointer("root", self.root)
            return True
        # Walk down as in any binary search tree, remembering the path.
        path: list[TracedNode] = []
        cur = self.root
        while cur is not None:
            self.nodes.pointer("cur", cur)
            here = cur.value
            if key == here:
                self.nodes.drop("cur")
                return False
            path.append(cur)
            cur = cur.left if key < here else cur.right
        node = self.create(key)
        if key < path[-1].peek():
            path[-1].left = node
        else:
            path[-1].right = node
        self.nodes.pointer("cur", node)

        # The search-tree order holds. Restore the heap order: a rotation keeps the first and mends the second.
        while path and self.priority(node) > self.priority(path[-1]):
            parent = path.pop()
            side = "right" if parent.left is node else "left"
            self.t.note(f"{node.peek()} has priority {self.priority(node)}, higher than {self.priority(parent)} "
                        f"of its parent {parent.peek()}: rotate {side} at {parent.peek()}")
            self.rotate_up(node, parent, path[-1] if path else None)
        self.nodes.drop("cur")
        return True

    def remove(self, key: int) -> bool:
        """Rotate the key's node down until it is a leaf, then cut it off. False if it was not there."""
        if self.root is None:
            return False
        parent = None
        node = self.root
        while node is not None:
            self.nodes.pointer("cur", node)
            here = node.value
            if key == here:
                break
            parent = node
            node = node.left if key < here else node.right
        if node is None:
            self.nodes.drop("cur")
            return False

        # Each rotation lifts the child with the higher priority, so the heap order holds everywhere else.
        while node.left is not None or node.right is not None:
            if node.right is None:
                child = node.left
                self.t.note(f"Remove {key}: lift {child.peek()}, its only child")
            elif node.left is None:
                child = node.right
                self.t.note(f"Remove {key}: lift {child.peek()}, its only child")
            else:
                child = node.left if self.priority(node.left) >= self.priority(node.right) else node.right
                self.t.note(f"Remove {key}: lift {child.peek()}, the child with the higher priority "
                            f"({self.priority(node.left)} on the left, {self.priority(node.right)} on the right)")
            self.rotate_up(child, node, parent)
            parent = child
        if parent is None:
            self.root = None
            self.nodes.pointer("root", self.root)
        elif parent.left is node:
            parent.left = None
        else:
            parent.right = None
        self.nodes.drop("cur")
        self.nodes.free(node)
        return True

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

    def create(self, key: int) -> TracedNode:
        """A new node with the next random priority, shown beside it."""
        priority = self.prng.next_int(PRIORITY_BOUND)
        self.priorities.append(priority)
        node = self.nodes.create(key)
        node.note(f"p={priority}")
        return node

    def priority(self, node: TracedNode) -> int:
        return self.priorities[node.id]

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
    tree = Treap(t, Prng(input["seed"]))
    for name, key in input["operations"]:
        if name == "insert":
            tree.insert(key)
        elif name == "contains":
            tree.contains(key)
        elif name == "remove":
            tree.remove(key)
        t.set("height", tree.height())
