"""A B-tree: a search tree whose nodes hold several keys, kept shallow by splitting full nodes."""

from algoviz import TracedNode, Tracer


class BTree:
    """Keys in a B-tree of a given order: the most children a node may have.

    A node holds at most `order - 1` keys in increasing order. A node that is not a leaf
    has one more child than it has keys: child `i` holds the keys that lie between key
    `i - 1` and key `i`. Every leaf is at the same depth.
    """

    def __init__(self, t: Tracer, order: int) -> None:
        self.t = t
        self.order = order
        self.nodes = t.nodes("tree", layout="tree")
        self.root: TracedNode | None = None

    def find(self, node: TracedNode, key: int) -> int:
        """The position in `node` of the first key that is not less than `key`."""
        i = 0
        while i < node.key_count() and node.key(i) < key:
            i += 1
        return i

    def contains(self, key: int) -> bool:
        """Is the key in the tree? One node on each level is read."""
        node = self.root
        found = False
        while node is not None and not found:
            self.nodes.pointer("cur", node)
            i = self.find(node, key)
            if i < node.key_count() and node.peek_key(i) == key:
                found = True
            elif node.child_count() == 0:
                node = None
            else:
                node = node.child_at(i)
        self.nodes.drop("cur")
        return found

    def insert(self, key: int) -> bool:
        """Add a key to the leaf where it belongs, then split any node left too full. False if it was there."""
        if self.root is None:
            self.root = self.nodes.create_keys([key])
            self.nodes.pointer("root", self.root)
            return True
        # Walk down to a leaf, remembering each node passed and the child taken from it.
        path: list[TracedNode] = []
        slots: list[int] = []
        node = self.root
        while True:
            self.nodes.pointer("cur", node)
            i = self.find(node, key)
            if i < node.key_count() and node.peek_key(i) == key:
                self.nodes.drop("cur")
                return False
            if node.child_count() == 0:
                break
            path.append(node)
            slots.append(i)
            node = node.child_at(i)
        keys = node.keys()
        keys.insert(i, key)
        node.set_keys(keys)
        self.nodes.drop("cur")

        # A node with `order` keys has one too many: split it, which may fill the node above.
        while node.key_count() == self.order:
            node = self.split(node, path, slots)
        return True

    def split(self, node: TracedNode, path: list[TracedNode], slots: list[int]) -> TracedNode:
        """Move the middle key of `node` up and the keys after it to a new node. Returns the node above."""
        keys = node.keys()
        children = node.children()
        middle = (self.order - 1) // 2
        self.t.note(f"{self.order} keys are one too many: move {keys[middle]} up and split the rest around it")
        right = self.nodes.create_keys(keys[middle + 1:])
        if not path:
            # The root itself was split: the tree grows a level, at the top.
            above = self.nodes.create_keys([keys[middle]])
            above.set_children([node, right])
            self.root = above
            self.nodes.pointer("root", self.root)
        else:
            above = path.pop()
            slot = slots.pop()
            above_keys = above.keys()
            above_keys.insert(slot, keys[middle])
            above.set_keys(above_keys)
            above_children = above.children()
            above_children.insert(slot + 1, right)
            above.set_children(above_children)
        if children:
            right.set_children(children[middle + 1:])
            node.set_children(children[:middle + 1])
        node.set_keys(keys[:middle])
        return above

    def to_list(self) -> list[int]:
        """The keys in increasing order, untraced."""
        keys: list[int] = []

        def walk(node: TracedNode) -> None:
            for i in range(node.key_count()):
                if node.child_count() > 0:
                    walk(node.child_at(i))
                keys.append(node.peek_key(i))
            if node.child_count() > 0:
                walk(node.child_at(node.key_count()))

        if self.root is not None:
            walk(self.root)
        return keys


def run(input: dict, t: Tracer) -> None:
    tree = BTree(t, input["order"])
    t.set("order", input["order"])
    for name, key in input["operations"]:
        if name == "insert":
            tree.insert(key)
        elif name == "contains":
            tree.contains(key)
