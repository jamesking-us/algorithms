"""A 2-3 tree: a search tree of 2-nodes and 3-nodes whose leaves are all at the same depth."""

from algoviz import TracedNode, Tracer


class TwoThreeTree:
    """Keys in a 2-3 tree.

    A 2-node holds one key and, unless it is a leaf, two children; a 3-node holds two keys
    and three children. Child i holds the keys between key i - 1 and key i. A new key goes
    into a leaf. A leaf that then holds three keys is a 4-node, which is not allowed: it
    splits into two 2-nodes and pushes its middle key up into its parent, which may split in
    turn. Only a split of the root makes the tree taller, by one level at the top.
    """

    def __init__(self, t: Tracer) -> None:
        self.t = t
        self.nodes = t.nodes("tree", layout="tree")
        self.root: TracedNode | None = None
        self.height = 0

    def find(self, node: TracedNode, key: int) -> int:
        """The position in `node` of the first key that is not less than `key`: which child to follow."""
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
        """Add a key to the leaf where its search ends, then split any 4-node on the way back up. False if it was there."""
        if self.root is None:
            self.root = self.nodes.create_keys([key])
            self.nodes.pointer("root", self.root)
            self.grow()
            return True
        # Walk down to a leaf, remembering the nodes passed.
        path: list[TracedNode] = []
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
            node = node.child_at(i)
        keys = node.keys()
        keys.insert(i, key)
        node.set_keys(keys)
        self.nodes.drop("cur")

        while node.key_count() == 3:
            node = self.split(node, path)
        return True

    def split(self, node: TracedNode, path: list[TracedNode]) -> TracedNode:
        """Split the 4-node `node` into two 2-nodes and push its middle key up. Returns the node above."""
        small, middle, large = node.keys()
        children = node.children()
        self.t.note(f"[{small}, {middle}, {large}] is a 4-node: push {middle} up, keep {small} and {large} as two 2-nodes")
        right = self.nodes.create_keys([large])
        if not path:
            # The root itself split: a new root above it, and every leaf is one level deeper.
            above = self.nodes.create_keys([middle])
            above.set_children([node, right])
            self.root = above
            self.nodes.pointer("root", self.root)
            self.grow()
        else:
            above = path.pop()
            slot = above.children().index(node)
            above_keys = above.keys()
            above_keys.insert(slot, middle)
            above.set_keys(above_keys)
            above_children = above.children()
            above_children.insert(slot + 1, right)
            above.set_children(above_children)
        if children:
            right.set_children(children[2:])
            node.set_children(children[:2])
        node.set_keys([small])
        return above

    def grow(self) -> None:
        self.height += 1
        self.t.set("height", self.height)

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
    tree = TwoThreeTree(t)
    for name, key in input["operations"]:
        if name == "insert":
            tree.insert(key)
        elif name == "contains":
            tree.contains(key)
