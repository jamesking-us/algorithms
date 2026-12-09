"""A pairing heap: a min-heap as one multiway tree, tidied up by pairing the root's children when the root is removed."""

from algoviz import TracedNode, TracedNodes, Tracer


class PairingHeap:
    """A min-heap of distinct integers as one heap-ordered tree in which a node may have any number of children.

    Two trees meld in one comparison: the root with the larger key becomes the first child of
    the other. Insert and decrease-key are a meld each. Delete-min removes the root and must
    meld its children back into one tree, which it does in two passes: meld them in pairs from
    left to right, then meld the results from right to left. The tree hangs under the head H;
    while the root is being replaced, the trees waiting to be melded hang there side by side.
    """

    def __init__(self, t: Tracer, nodes: TracedNodes) -> None:
        self.t = t
        self.nodes = nodes
        self.head = nodes.create(0, "H")
        self.root: TracedNode | None = None
        self.parent: dict[int, TracedNode | None] = {}  # by node number
        self.by_key: dict[int, TracedNode] = {}  # to find the node an operation names
        self.size = 0

    def meld(self, a: TracedNode, b: TracedNode) -> TracedNode:
        """Two trees become one: the root with the larger key becomes the first child of the other."""
        a_key = a.value
        b_key = b.value
        if b_key < a_key:
            a, b = b, a
        a.set_children([b] + a.children())
        self.parent[b.id] = a
        return a

    def set_root(self, root: TracedNode | None) -> None:
        self.root = root
        self.head.set_children([] if root is None else [root])
        self.nodes.pointer("root", root)

    def insert(self, key: int) -> None:
        """A new key is a tree of one node: meld it with the root."""
        node = self.nodes.create(key)
        self.parent[node.id] = None
        self.by_key[key] = node
        if self.root is None:
            self.set_root(node)
        else:
            self.head.set_children([self.root, node])
            self.set_root(self.meld(self.root, node))
        self.size += 1
        self.t.set("size", self.size)

    def decrease_key(self, key: int, smaller: int) -> None:
        """Lower a key. Unless the node is the root, cut it out with its subtree and meld that with the root."""
        x = self.by_key.pop(key)
        self.by_key[smaller] = x
        x.value = smaller
        p = self.parent[x.id]
        if p is None:
            return  # the root only gets smaller: the order holds
        self.t.note(f"Cut {smaller} from its parent {p.peek()} and meld it with the root")
        p.set_children([child for child in p.children() if child is not x])
        self.parent[x.id] = None
        self.head.set_children([self.root, x])
        self.set_root(self.meld(self.root, x))

    def extract_min(self) -> int | None:
        """Remove the root, then meld its children back into one tree in two passes."""
        if self.root is None:
            self.t.note("The heap is empty: nothing to extract")
            return None
        top = self.root
        key = top.peek()
        self.t.set("extracted", key)
        del self.by_key[key]
        trees = top.children()
        top.set_children([])
        self.head.set_children(trees)
        self.nodes.free(top)
        for tree in trees:
            self.parent[tree.id] = None
        self.size -= 1
        self.t.set("size", self.size)
        if len(trees) <= 1:
            self.set_root(trees[0] if trees else None)  # nothing to pair
            return key

        # First pass, left to right: meld the first two trees, then the next two, and so on.
        self.t.note(f"First pass: meld the {len(trees)} subtrees in pairs, from left to right")
        paired: list[TracedNode] = []
        i = 0
        while i + 1 < len(trees):
            self.nodes.pointer("a", trees[i])
            self.nodes.pointer("b", trees[i + 1])
            paired.append(self.meld(trees[i], trees[i + 1]))
            self.head.set_children(paired + trees[i + 2:])
            i += 2
        if i < len(trees):
            paired.append(trees[i])  # an odd one out waits for the second pass
        self.nodes.drop("a")
        self.nodes.drop("b")

        # Second pass, right to left: meld each tree into the one built from those after it.
        self.t.note(f"Second pass: meld the {len(paired)} trees into one, from right to left")
        whole = paired.pop()
        while paired:
            self.nodes.pointer("a", paired[-1])
            self.nodes.pointer("b", whole)
            whole = self.meld(paired.pop(), whole)
            self.head.set_children(paired + [whole])
        self.nodes.drop("a")
        self.nodes.drop("b")
        self.set_root(whole)
        return key

    def to_list(self) -> list[int]:
        """The keys in the order of a walk from the root, untraced."""
        keys = []
        stack = [] if self.root is None else [self.root]
        while stack:
            node = stack.pop()
            keys.append(node.peek())
            stack.extend(reversed(node.children()))
        return keys


def run(input: dict, t: Tracer) -> None:
    nodes = t.nodes("heap", "tree")
    heap = PairingHeap(t, nodes)
    for operation in input["operations"]:
        if operation[0] == "insert":
            heap.insert(operation[1])
        elif operation[0] == "extract_min":
            heap.extract_min()
        elif operation[0] == "decrease":
            heap.decrease_key(operation[1], operation[2])
