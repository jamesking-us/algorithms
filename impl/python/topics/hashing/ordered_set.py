"""An ordered set: a set that keeps its keys in order, so it can answer "what is the nearest key?"."""

from algoviz import TracedList, TracedNode, Tracer


class OrderedSet:
    """A set of integers kept in a binary search tree.

    A hash set can only say whether a key is present. This one can also find the smallest
    and largest keys, the nearest key on either side of a value, and every key in a range.
    """

    def __init__(self, t: Tracer) -> None:
        self.t = t
        self.nodes = t.nodes("tree", layout="tree")
        self.root: TracedNode | None = None
        self.count = 0
        self._shown: list[TracedNode] = []  # nodes marked by the last range query
        self._best_shown = False

    def _tidy(self) -> None:
        """Take down what the previous query left on screen."""
        if self._best_shown:
            self.nodes.drop("best")
            self._best_shown = False
        for node in self._shown:
            node.mark("idle")
        self._shown = []

    def add(self, key: int) -> bool:
        """Add a key. Returns False if it was already there."""
        self._tidy()
        if self.root is None:
            self.root = self.nodes.create(key)
            self.nodes.pointer("root", self.root)
            self.count += 1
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
        self.count += 1
        return True

    def contains(self, key: int) -> bool:
        self._tidy()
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
        if self.root is not None:
            self.nodes.drop("cur")
        return found

    def first(self) -> int | None:
        """The smallest key: keep going left. None if the set is empty."""
        self._tidy()
        if self.root is None:
            return None
        cur = self.root
        self.nodes.pointer("cur", cur)
        while cur.left is not None:
            cur = cur.left
            self.nodes.pointer("cur", cur)
        key = cur.value
        self.nodes.drop("cur")
        return key

    def last(self) -> int | None:
        """The largest key: keep going right. None if the set is empty."""
        self._tidy()
        if self.root is None:
            return None
        cur = self.root
        self.nodes.pointer("cur", cur)
        while cur.right is not None:
            cur = cur.right
            self.nodes.pointer("cur", cur)
        key = cur.value
        self.nodes.drop("cur")
        return key

    def floor(self, x: int) -> int | None:
        """The largest key that is x or smaller, or None if every key is larger."""
        self._tidy()
        best = None
        cur = self.root
        while cur is not None:
            self.nodes.pointer("cur", cur)
            here = cur.value
            if here > x:
                cur = cur.left  # too large, and so is everything to its right
            else:
                # Small enough. Anything better is larger than this key, so it is to the right.
                best = cur
                self.nodes.pointer("best", best)
                self._best_shown = True
                if here == x:
                    break
                cur = cur.right
        if self.root is not None:
            self.nodes.drop("cur")
        return None if best is None else best.peek()

    def ceiling(self, x: int) -> int | None:
        """The smallest key that is x or larger, or None if every key is smaller."""
        self._tidy()
        best = None
        cur = self.root
        while cur is not None:
            self.nodes.pointer("cur", cur)
            here = cur.value
            if here < x:
                cur = cur.right  # too small, and so is everything to its left
            else:
                # Large enough. Anything better is smaller than this key, so it is to the left.
                best = cur
                self.nodes.pointer("best", best)
                self._best_shown = True
                if here == x:
                    break
                cur = cur.left
        if self.root is not None:
            self.nodes.drop("cur")
        return None if best is None else best.peek()

    def range(self, low: int, high: int, out: TracedList) -> None:
        """Append every key from low to high, in increasing order, to the output."""
        self._tidy()
        self._collect(self.root, low, high, out)

    def _collect(self, node: TracedNode | None, low: int, high: int, out: TracedList) -> None:
        if node is None:
            return
        self.t.enter("collect", node=node.peek())
        here = node.value
        if low < here:
            self._collect(node.left, low, high, out)  # the left subtree may hold keys in the range
        if low <= here <= high:
            out.append(here)
            node.mark("path")
            self._shown.append(node)
        if here < high:
            self._collect(node.right, low, high, out)  # and so may the right
        self.t.exit()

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
    keys = OrderedSet(t)
    result = None
    for operation in input["operations"]:
        name = operation[0]
        if name == "add":
            keys.add(operation[1])
        elif name == "contains":
            keys.contains(operation[1])
        elif name == "first":
            key = keys.first()
            t.note("The set is empty" if key is None else f"The smallest key is {key}")
        elif name == "last":
            key = keys.last()
            t.note("The set is empty" if key is None else f"The largest key is {key}")
        elif name == "floor":
            x = operation[1]
            key = keys.floor(x)
            t.note(f"No key is {x} or smaller" if key is None else f"The largest key that is {x} or smaller is {key}")
        elif name == "ceiling":
            x = operation[1]
            key = keys.ceiling(x)
            t.note(f"No key is {x} or larger" if key is None else f"The smallest key that is {x} or larger is {key}")
        elif name == "range":
            if result is None:
                result = t.list("result")
            keys.range(operation[1], operation[2], result)
