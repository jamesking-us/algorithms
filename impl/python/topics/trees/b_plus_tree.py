"""A B+ tree: every key lives in a leaf, the nodes above only steer, and the leaves are linked in order."""

from algoviz import TracedList, TracedNode, Tracer


class BPlusTree:
    """Keys in a B+ tree of a given order: the most children an internal node may have.

    A leaf holds at most `order - 1` keys and a link to the next leaf on its right. An
    internal node holds at most `order - 1` separators and one more child than separators:
    child `i` holds the keys from separator `i - 1` up to, but not including, separator `i`.
    Every key is in a leaf, and every leaf is at the same depth.
    """

    def __init__(self, t: Tracer, order: int) -> None:
        self.t = t
        self.order = order
        self.nodes = t.nodes("tree", layout="tree")
        self.root: TracedNode | None = None
        self.scanned: list[TracedNode] = []  # leaves still marked by the last range scan

    def child_for(self, node: TracedNode, key: int) -> int:
        """The child of an internal node to follow for `key`: one past the last separator that is not greater."""
        i = 0
        while i < node.key_count() and key >= node.key(i):
            i += 1
        return i

    def position(self, leaf: TracedNode, key: int) -> int:
        """The position in a leaf of the first key that is not less than `key`."""
        i = 0
        while i < leaf.key_count() and leaf.key(i) < key:
            i += 1
        return i

    def contains(self, key: int) -> bool:
        """Is the key in the tree? The search always goes down to a leaf."""
        self.clear_scan()
        if self.root is None:
            return False
        node = self.root
        self.nodes.pointer("cur", node)
        while node.child_count() > 0:
            i = self.child_for(node, key)
            if i > 0 and node.peek_key(i - 1) == key:
                self.t.note(f"{key} is here only as a signpost: if the key is stored, it is in a leaf below, to the right")
            node = node.child_at(i)
            self.nodes.pointer("cur", node)
        i = self.position(node, key)
        found = i < node.key_count() and node.peek_key(i) == key
        self.nodes.drop("cur")
        return found

    def insert(self, key: int) -> bool:
        """Add a key to the leaf where it belongs, then split any node left too full. False if it was there."""
        self.clear_scan()
        if self.root is None:
            self.root = self.nodes.create_keys([key])
            self.nodes.pointer("root", self.root)
            return True
        # Walk down to a leaf, remembering each node passed and the child taken from it.
        path: list[TracedNode] = []
        slots: list[int] = []
        node = self.root
        self.nodes.pointer("cur", node)
        while node.child_count() > 0:
            i = self.child_for(node, key)
            path.append(node)
            slots.append(i)
            node = node.child_at(i)
            self.nodes.pointer("cur", node)
        i = self.position(node, key)
        if i < node.key_count() and node.peek_key(i) == key:
            self.nodes.drop("cur")
            return False
        keys = node.keys()
        keys.insert(i, key)
        node.set_keys(keys)
        self.nodes.drop("cur")

        # A node with `order` keys has one too many. Splitting it adds a separator to the node above.
        if node.key_count() == self.order:
            node = self.split_leaf(node, path, slots)
            while node.key_count() == self.order:
                node = self.split_internal(node, path, slots)
        return True

    def split_leaf(self, leaf: TracedNode, path: list[TracedNode], slots: list[int]) -> TracedNode:
        """Move the upper half of a leaf to a new leaf and COPY its first key up. Returns the node above."""
        keys = leaf.keys()
        middle = self.order // 2
        self.t.note(f"{self.order} keys are one too many for a leaf: {keys[middle]} and the keys after it move to a new leaf, "
                    f"and a copy of {keys[middle]} goes up as the separator")
        right = self.nodes.create_keys(keys[middle:])
        above = self.add_above(leaf, keys[middle], right, path, slots)
        if leaf.next is not None:
            right.next = leaf.next
        leaf.next = right  # the new leaf takes its place in the chain
        leaf.set_keys(keys[:middle])
        return above

    def split_internal(self, node: TracedNode, path: list[TracedNode], slots: list[int]) -> TracedNode:
        """MOVE the middle separator of an internal node up and those after it to a new node. Returns the node above."""
        keys = node.keys()
        children = node.children()
        middle = self.order // 2
        self.t.note(f"{self.order} separators are one too many: {keys[middle]} moves up, "
                    "and the separators after it move to a new node")
        right = self.nodes.create_keys(keys[middle + 1:])
        above = self.add_above(node, keys[middle], right, path, slots)
        right.set_children(children[middle + 1:])
        node.set_children(children[:middle + 1])
        node.set_keys(keys[:middle])
        return above

    def add_above(self, node: TracedNode, separator: int, right: TracedNode,
                  path: list[TracedNode], slots: list[int]) -> TracedNode:
        """Put `separator` and the new node `right` into the parent of `node`, just after it. Returns the parent."""
        if not path:
            # The root itself was split: the tree grows a level, at the top.
            above = self.nodes.create_keys([separator])
            above.set_children([node, right])
            self.root = above
            self.nodes.pointer("root", self.root)
            return above
        above = path.pop()
        slot = slots.pop()
        above_keys = above.keys()
        above_keys.insert(slot, separator)
        above.set_keys(above_keys)
        above_children = above.children()
        above_children.insert(slot + 1, right)
        above.set_children(above_children)
        return above

    def range_scan(self, low: int, high: int, found: TracedList) -> None:
        """Append every key from `low` to `high` inclusive to `found`, in increasing order."""
        self.clear_scan()
        if self.root is None:
            return
        self.t.note(f"Keys from {low} to {high}: walk down once, to the leaf where {low} would be")
        leaf = self.root
        self.nodes.pointer("cur", leaf)
        while leaf.child_count() > 0:
            leaf = leaf.child_at(self.child_for(leaf, low))
            self.nodes.pointer("cur", leaf)
        self.t.note(f"Now read along the leaves, following their links, until a key is greater than {high}")
        past = False
        while True:
            i = 0
            while i < leaf.key_count() and not past:
                key = leaf.key(i)
                if key > high:
                    past = True
                elif key >= low:
                    found.append(key)
                i += 1
            leaf.mark("visited")
            self.scanned.append(leaf)
            if past or leaf.next is None:
                break
            leaf = leaf.next
            self.nodes.pointer("cur", leaf)
        self.nodes.drop("cur")

    def clear_scan(self) -> None:
        """Remove the marks the last range scan left on the leaves it read."""
        for leaf in self.scanned:
            leaf.mark("idle")
        self.scanned.clear()

    def first_leaf(self) -> TracedNode | None:
        """The leftmost leaf, untraced."""
        node = self.root
        while node is not None and node.child_count() > 0:
            node = node.child_at(0)
        return node

    def to_list(self) -> list[int]:
        """The keys in increasing order, read along the chain of leaves, untraced."""
        keys: list[int] = []
        leaf = self.first_leaf()
        while leaf is not None:
            keys.extend(leaf.keys())
            leaf = leaf.next
        return keys


def run(input: dict, t: Tracer) -> None:
    tree = BPlusTree(t, input["order"])
    t.set("order", input["order"])
    for operation in input["operations"]:
        name = operation[0]
        if name == "insert":
            tree.insert(operation[1])
        elif name == "contains":
            tree.contains(operation[1])
        elif name == "range":
            found = t.list(f"keys {operation[1]}..{operation[2]}")
            tree.range_scan(operation[1], operation[2], found)
