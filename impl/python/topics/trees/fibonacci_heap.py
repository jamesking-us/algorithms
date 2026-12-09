"""A Fibonacci heap: a lazy min-heap that tidies up only when the minimum is taken out."""

from algoviz import TracedNode, TracedNodes, Tracer


class FibonacciHeap:
    """A min-heap of distinct integers as a list of heap-ordered trees, the root list.

    Insert only adds a one-node tree to the root list. Extract-min does the postponed work:
    it consolidates the roots until no two have the same degree. Decrease-key cuts a node
    that has become smaller than its parent and makes it a root; a parent that loses a
    second child is cut as well, which keeps every tree bushy. A node that has lost one child
    is marked, and drawn black.
    """

    def __init__(self, t: Tracer, nodes: TracedNodes) -> None:
        self.t = t
        self.nodes = nodes
        self.head = nodes.create(0, "H")
        self.roots: list[TracedNode] = []
        self.min: TracedNode | None = None
        self.parent: dict[int, TracedNode | None] = {}  # by node number
        self.marked: dict[int, bool] = {}
        self.by_key: dict[int, TracedNode] = {}  # to find the node an operation names
        self.size = 0

    def show_size(self) -> None:
        self.t.set("size", self.size)
        self.t.set("roots", len(self.roots))

    def insert(self, key: int) -> None:
        """Add a one-node tree to the root list, and nothing more."""
        x = self.nodes.create(key)
        self.parent[x.id] = None
        self.marked[x.id] = False
        self.by_key[key] = x
        self.roots.append(x)
        self.head.set_children(self.roots)
        if self.min is None:
            self.set_min(x)
        else:
            x_key = x.value
            min_key = self.min.value
            if x_key < min_key:
                self.set_min(x)
        self.size += 1
        self.show_size()

    def set_min(self, x: TracedNode | None) -> None:
        self.min = x
        self.nodes.pointer("min", x)

    def extract_min(self) -> int | None:
        """Take out the minimum root, make its children roots, then consolidate."""
        z = self.min
        if z is None:
            self.t.note("The heap is empty: nothing to extract")
            return None
        key = z.peek()
        self.t.set("extracted", key)
        del self.by_key[key]
        children = z.children()
        z.set_children([])
        for child in children:
            self.parent[child.id] = None
            self.unmark(child)
        at = self.roots.index(z)
        self.roots[at:at + 1] = children
        self.head.set_children(self.roots)
        self.nodes.free(z)
        self.size -= 1
        if self.roots:
            self.consolidate()
        else:
            self.set_min(None)
        self.show_size()
        return key

    def consolidate(self) -> None:
        """Link roots of equal degree until every degree occurs once. A[d] is the root of degree d seen so far."""
        self.t.note("Consolidate: link roots of the same degree until no two are left")
        table: list[TracedNode | None] = []
        for w in list(self.roots):
            self.nodes.pointer("w", w)
            x = w
            d = x.child_count()
            while d < len(table) and table[d] is not None:
                y = table[d]
                x_key = x.value
                y_key = y.value
                if y_key < x_key:
                    x, y = y, x
                self.link(y, x)
                table[d] = None
                self.nodes.drop(f"A[{d}]")
                d += 1
            while len(table) <= d:
                table.append(None)
            table[d] = x
            self.nodes.pointer(f"A[{d}]", x)
        self.nodes.drop("w")
        for d in range(len(table)):
            if table[d] is not None:
                self.nodes.drop(f"A[{d}]")
        # The new minimum is one of the few roots left.
        best = self.roots[0]
        best_key = best.value
        for root in self.roots[1:]:
            key = root.value
            if key < best_key:
                best = root
                best_key = key
        self.set_min(best)

    def link(self, y: TracedNode, x: TracedNode) -> None:
        """Root y, with the larger key, becomes the last child of root x."""
        self.roots.remove(y)
        x.set_children(x.children() + [y])
        self.head.set_children(self.roots)
        self.parent[y.id] = x
        self.unmark(y)

    def decrease_key(self, key: int, smaller: int) -> None:
        """Lower a key. If it is now smaller than its parent's, cut it off and make it a root."""
        x = self.by_key.pop(key)
        self.by_key[smaller] = x
        x.value = smaller
        p = self.parent[x.id]
        if p is not None:
            parent_key = p.value
            if smaller < parent_key:
                self.t.note(f"{smaller} is now smaller than its parent {parent_key}: cut it off")
                self.cut(x, p)
                self.cascading_cut(p)
            else:
                self.t.note(f"{smaller} is not smaller than its parent {parent_key}: the order holds, nothing moves")
        min_key = self.min.value
        if smaller < min_key:
            self.set_min(x)
        self.show_size()

    def cut(self, x: TracedNode, p: TracedNode) -> None:
        """Move x, with its subtree, from under p to the root list."""
        p.set_children([child for child in p.children() if child is not x])
        self.roots.append(x)
        self.head.set_children(self.roots)
        self.parent[x.id] = None
        self.unmark(x)

    def cascading_cut(self, y: TracedNode) -> None:
        """y has just lost a child. The first time, mark it; the second time, cut it too and go up."""
        z = self.parent[y.id]
        if z is None:
            return  # a root may lose any number of children
        if not self.marked[y.id]:
            self.marked[y.id] = True
            y.colour("black")
            self.t.note(f"{y.peek()} has lost a child: mark it")
        else:
            self.t.note(f"{y.peek()} was marked and has lost a second child: cut it too")
            self.cut(y, z)
            self.cascading_cut(z)

    def unmark(self, x: TracedNode) -> None:
        if self.marked[x.id]:
            self.marked[x.id] = False
            x.colour("")


def run(input: dict, t: Tracer) -> None:
    nodes = t.nodes("heap", "tree")
    heap = FibonacciHeap(t, nodes)
    for operation in input["operations"]:
        if operation[0] == "insert":
            heap.insert(operation[1])
        elif operation[0] == "extract_min":
            heap.extract_min()
        elif operation[0] == "decrease":
            heap.decrease_key(operation[1], operation[2])
