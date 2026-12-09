"""A Cartesian tree: a heap by value whose in-order walk gives back the array, built in O(n) with a stack."""

from algoviz import TracedNode, Tracer


class CartesianTree:
    """The Cartesian tree of an array of integers.

    The root holds the smallest value. The values to its left in the array form its left
    subtree and those to its right its right subtree, built the same way. So the tree is a
    min-heap by value and, by position, a search tree: an in-order walk reads the array.
    Node i stands for position i (nodes are created in order, so a node's id is its position).
    """

    def __init__(self, t: Tracer, values: list[int]) -> None:
        self.t = t
        self.values = t.array("values", values)
        self.nodes = t.nodes("tree", layout="tree")
        self.stack = t.stack("stack")
        self.at: list[TracedNode] = []  # the node for each position
        self.root: TracedNode | None = None
        self.marked: list[TracedNode] = []  # nodes the last query marked
        t.legend("frontier", "On the stack")
        self._build()

    def _build(self) -> None:
        """Add the values from left to right. The stack holds the right spine: the nodes that can still gain a right child."""
        for i in range(self.values.size()):
            self.values.pointer("i", i)
            node = self.nodes.create(self.values.get(i))
            self.at.append(node)
            # Every spine node with a larger value belongs below the new node: pop them.
            last = -1  # the last position popped: the top of the new node's left subtree
            while not self.stack.empty() and self.values.less(i, self.stack.top()):
                last = self.stack.pop()
                self.at[last].mark("done")  # off the spine: its subtree is final
            if self.stack.empty():
                self.root = node  # smaller than everything so far
                self.nodes.pointer("root", node)
            else:
                self.at[self.stack.top()].right = node
            if last >= 0:
                node.left = self.at[last]
            self.stack.push(i)
            node.mark("frontier")
        self.values.pointer("i", -1)
        self.t.note("Every value is in. The nodes left on the stack are the right spine, from the root down")
        while not self.stack.empty():
            position = self.stack.pop()
            self.at[position].mark("done")

    def range_min(self, lo: int, hi: int) -> int:
        """The minimum of values[lo..hi]. It is the first node on the way down from the root whose position lies in the range."""
        for node in self.marked:
            node.mark("done")
        self.marked = []
        self.values.range("query", lo, hi)
        node = self.root
        position = node.id
        while position < lo or position > hi:
            self.nodes.pointer("cur", node)
            node.mark("rejected")
            self.marked.append(node)
            node = node.right if position < lo else node.left  # the whole range lies on one side
            position = node.id
        self.nodes.pointer("cur", node)
        smallest = node.value
        node.mark("path")
        self.marked.append(node)
        self.t.set("min", smallest)
        self.nodes.drop("cur")
        return smallest

    def in_order(self) -> list[int]:
        """The values read by an in-order walk, untraced."""
        found: list[int] = []
        stack: list[TracedNode] = []
        node = self.root
        while stack or node is not None:
            while node is not None:
                stack.append(node)
                node = node.left
            node = stack.pop()
            found.append(node.peek())
            node = node.right
        return found


def run(input: dict, t: Tracer) -> None:
    tree = CartesianTree(t, input["values"])
    for lo, hi in input["queries"]:
        tree.range_min(lo, hi)
