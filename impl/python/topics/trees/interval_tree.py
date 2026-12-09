"""An interval tree: a binary search tree of intervals in which every node knows the largest end point below it."""

from algoviz import TracedNode, Tracer

LOW = 0  # where a node keeps the two ends of its interval
HIGH = 1


def show(low: int, high: int) -> str:
    """How an interval is written in captions."""
    return f"[{low}, {high}]"


class IntervalTree:
    """Closed intervals `[low, high]` of integers, with queries for the ones that overlap a given interval.

    The tree is a binary search tree ordered by `low` (and by `high` among equal lows). Each
    node also stores `max`: the largest `high` among the intervals in its subtree. That one
    number lets a query rule out a whole subtree without looking inside it.

    Nothing here rebalances the tree: the intervals are expected in an order that keeps it
    shallow. A real one adds `max` to a red-black tree and repairs it in every rotation.
    """

    def __init__(self, t: Tracer) -> None:
        self.t = t
        self.nodes = t.nodes("tree", layout="tree")
        self.root: TracedNode | None = None
        self.maxes: list[int] = []  # the largest end point in each node's subtree, by node id
        self.marked: list[TracedNode] = []  # nodes still marked by the last query

    def insert(self, low: int, high: int) -> bool:
        """Add an interval as a leaf and raise `max` on the way back up. False if it was already there."""
        self.clear_marks()
        if self.root is None:
            self.root = self.create(low, high)
            self.nodes.pointer("root", self.root)
            return True
        # Walk down as in any binary search tree, remembering the path.
        path: list[TracedNode] = []
        goes_left = False
        cur = self.root
        while cur is not None:
            self.nodes.pointer("cur", cur)
            start = cur.key(LOW)
            end = cur.peek_key(HIGH)
            if low == start and high == end:
                self.nodes.drop("cur")
                return False
            path.append(cur)
            goes_left = low < start or (low == start and high < end)
            cur = cur.left if goes_left else cur.right
        node = self.create(low, high)
        if goes_left:
            path[-1].left = node
        else:
            path[-1].right = node
        self.nodes.drop("cur")

        # Every node on the path has the new interval below it. Once one already reaches as far, so do all above it.
        while path and self.maxes[path[-1].id] < high:
            above = path.pop()
            self.maxes[above.id] = high
            above.note(f"max {high}")
        return True

    def find_overlap(self, low: int, high: int) -> TracedNode | None:
        """One stored interval that overlaps `[low, high]`, or None. A single walk down the tree."""
        self.clear_marks()
        if self.root is None:
            return None
        self.t.set("query", show(low, high))
        cur = self.root
        found = None
        while cur is not None and found is None:
            self.nodes.pointer("cur", cur)
            start = cur.key(LOW)
            end = cur.key(HIGH)
            if start <= high and low <= end:
                found = cur
            elif cur.left is not None and self.maxes[cur.left.id] >= low:
                # Something on the left ends at or after `low`. If even that does not overlap, it starts
                # after `high`, and everything on the right starts later still.
                if cur.right is not None:
                    self.t.note(f"The left subtree reaches {self.maxes[cur.left.id]}, as far as the query: "
                                "if nothing there overlaps, nothing on the right can, so the right subtree is skipped")
                    self.reject(cur.right)
                cur = cur.left
            else:
                if cur.left is not None:
                    self.t.note(f"The left subtree reaches only {self.maxes[cur.left.id]}: "
                                f"every interval there ends before {low}, so the whole subtree is skipped")
                    self.reject(cur.left)
                cur = cur.right
        if found is not None:
            self.t.note(f"{show(found.peek_key(LOW), found.peek_key(HIGH))} overlaps {show(low, high)}")
            self.accept(found)
        else:
            self.t.note(f"The walk fell off the tree: nothing overlaps {show(low, high)}")
        self.nodes.drop("cur")
        return found

    def find_all(self, low: int, high: int) -> list[TracedNode]:
        """Every stored interval that overlaps `[low, high]`, in increasing order of `low`."""
        self.clear_marks()
        found: list[TracedNode] = []
        if self.root is None:
            return found
        self.t.set("query", show(low, high))
        self.collect(self.root, low, high, found)
        self.nodes.drop("cur")
        self.t.set("overlaps", len(found))
        return found

    def collect(self, node: TracedNode | None, low: int, high: int, found: list[TracedNode]) -> None:
        """Add the overlapping intervals of this subtree to `found`, in order, skipping what cannot overlap."""
        if node is None:
            return
        if self.maxes[node.id] < low:
            self.t.note(f"The subtree under {show(node.peek_key(LOW), node.peek_key(HIGH))} reaches only "
                        f"{self.maxes[node.id]}: every interval in it ends before {low}, so it is skipped")
            self.reject(node)
            return
        self.collect(node.left, low, high, found)
        self.nodes.pointer("cur", node)
        start = node.key(LOW)
        end = node.key(HIGH)
        if start <= high and low <= end:
            self.accept(node)
            found.append(node)
        if start <= high:
            self.collect(node.right, low, high, found)
        elif node.right is not None:
            self.t.note(f"{show(start, end)} starts after {high}, and everything to its right starts later still: "
                        "the right subtree is skipped")
            self.reject(node.right)

    def create(self, low: int, high: int) -> TracedNode:
        """A new leaf holding the two ends of its interval. The largest end point below it is its own."""
        self.maxes.append(high)
        node = self.nodes.create_keys([low, high])
        node.note(f"max {high}")
        return node

    def accept(self, node: TracedNode) -> None:
        """Mark a node whose interval is part of the answer."""
        node.mark("path")
        self.marked.append(node)

    def reject(self, node: TracedNode) -> None:
        """Mark the top of a subtree that a query ruled out without entering it."""
        node.mark("rejected")
        self.marked.append(node)

    def clear_marks(self) -> None:
        """Remove the marks the last query left."""
        for node in self.marked:
            node.mark("idle")
        self.marked.clear()

    def to_list(self) -> list[tuple[int, int]]:
        """The intervals in increasing order, untraced."""
        intervals = []
        stack = []
        node = self.root
        while stack or node is not None:
            while node is not None:
                stack.append(node)
                node = node.left
            node = stack.pop()
            intervals.append((node.peek_key(LOW), node.peek_key(HIGH)))
            node = node.right
        return intervals


def run(input: dict, t: Tracer) -> None:
    tree = IntervalTree(t)
    for name, low, high in input["operations"]:
        if name == "insert":
            tree.insert(low, high)
        elif name == "find_overlap":
            tree.find_overlap(low, high)
        elif name == "find_all":
            tree.find_all(low, high)
