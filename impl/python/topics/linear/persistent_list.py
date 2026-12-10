"""A persistent linked list: an update never changes a node. It copies the nodes from the head
down to the change and shares everything after it, so every earlier version stays intact."""

from algoviz import TracedNode, Tracer

REST = "rest"  # the link from a node to the rest of its list


def copying(index: int) -> str:
    """How many nodes come before position `index`, and so must be copied."""
    if index == 0:
        return "no node before it, so nothing to copy"
    if index == 1:
        return "copy the node before it"
    return f"copy the {index} nodes before it"


class PersistentList:
    """Every version of a list of integers. A version is nothing but the node it starts at.

    Nodes are never changed once they are linked into a version. Setting, inserting or removing
    at position i copies the i nodes before it and links the last copy to nodes that are
    already there, which the new version then shares with the old one.
    """

    def __init__(self, t: Tracer, values: list[int]) -> None:
        self.t = t
        self.nodes = t.nodes("versions", layout="tree")
        self.heads: list[TracedNode | None] = []
        self.marked: list[TracedNode] = []  # nodes the last operation marked
        t.legend("frontier", "New copy")
        t.legend("tree", "Shared")
        head: TracedNode | None = None
        for value in reversed(values):  # build from the back, each node in front of the last
            node = self.nodes.create(value)
            if head is not None:
                node.set_child(REST, head)
            head = node
        self._add_version(head)

    def count(self) -> int:
        """The number of versions."""
        return len(self.heads)

    def length(self, version: int) -> int:
        """The number of nodes in a version, untraced."""
        count = 0
        node = self.heads[version]
        while node is not None:
            count += 1
            node = node.child(REST)
        return count

    def _copy_prefix(self, version: int, index: int) -> tuple[TracedNode | None, TracedNode | None, TracedNode | None]:
        """Copy the first `index` nodes of a version, linked in the same order.

        Returns the first copy, the last copy, and the old node at position `index`, where the
        copying stopped.
        """
        self._clear_marks()
        first: TracedNode | None = None
        last: TracedNode | None = None
        old = self.heads[version]
        self.nodes.pointer("old", old)
        for _ in range(index):
            value = old.value
            copy = self.nodes.create(value)
            self._mark(copy, "frontier")
            if last is None:
                first = copy
            else:
                last.set_child(REST, copy)
            last = copy
            old = old.child(REST)
            self.nodes.pointer("old", old)
        return first, last, old

    def _join(self, first: TracedNode | None, last: TracedNode | None, rest: TracedNode | None) -> TracedNode | None:
        """Link the copied nodes to `rest`, which the new version shares. Returns its first node."""
        self.nodes.drop("old")
        if rest is not None:
            self._mark(rest, "tree")
        if last is None:
            return rest
        if rest is not None:
            last.set_child(REST, rest)
        return first

    def set(self, version: int, index: int, value: int) -> int:
        """A new version with position `index` holding `value`. Returns its number, or -1."""
        if index >= self.length(version):
            self.t.note(f"v{version} has no position {index}")
            return -1
        self.t.note(f"Set position {index} of v{version} to {value}: {copying(index)}")
        first, last, old = self._copy_prefix(version, index)
        fresh = self.nodes.create(value)
        self._mark(fresh, "frontier")
        if last is None:
            first = fresh
        else:
            last.set_child(REST, fresh)
        return self._add_version(self._join(first, fresh, old.child(REST)))

    def insert(self, version: int, index: int, value: int) -> int:
        """A new version with `value` inserted before position `index`. Returns its number, or -1."""
        if index > self.length(version):
            self.t.note(f"v{version} has no position {index}")
            return -1
        self.t.note(f"Insert {value} at position {index} of v{version}: {copying(index)}")
        first, last, old = self._copy_prefix(version, index)
        fresh = self.nodes.create(value)
        self._mark(fresh, "frontier")
        if last is None:
            first = fresh
        else:
            last.set_child(REST, fresh)
        return self._add_version(self._join(first, fresh, old))

    def remove(self, version: int, index: int) -> int:
        """A new version without position `index`. Returns its number, or -1."""
        if index >= self.length(version):
            self.t.note(f"v{version} has no position {index}")
            return -1
        self.t.note(f"Remove position {index} of v{version}: {copying(index)}")
        first, last, old = self._copy_prefix(version, index)
        return self._add_version(self._join(first, last, old.child(REST)))

    def get(self, version: int, index: int) -> int | None:
        """The value at position `index` of a version: a walk from that version's first node."""
        self._clear_marks()
        node = self.heads[version]
        self.nodes.pointer("cur", node)
        for _ in range(index):
            if node is None:
                break
            node = node.child(REST)
            self.nodes.pointer("cur", node)
        if node is None:
            self.nodes.drop("cur")
            self.t.note(f"v{version} has no position {index}")
            return None
        value = node.value
        self._mark(node, "path")
        self.nodes.drop("cur")
        self.t.note(f"Position {index} of v{version} holds {value}")
        return value

    def values(self, version: int) -> list[int]:
        """A version's values from the front, untraced."""
        found = []
        node = self.heads[version]
        while node is not None:
            found.append(node.peek())
            node = node.child(REST)
        return found

    def _add_version(self, head: TracedNode | None) -> int:
        number = len(self.heads)
        self.heads.append(head)
        if head is not None:
            # Name the versions that start at this node beside it.
            names = [f"v{v}" for v, other in enumerate(self.heads) if other is not None and other.id == head.id]
            head.note(" ".join(names))
        shown = " ".join(str(v) for v in self.values(number))
        self.t.set(f"v{number}", shown if shown != "" else "empty")
        return number

    def _mark(self, node: TracedNode, state: str) -> None:
        node.mark(state)
        self.marked.append(node)

    def _clear_marks(self) -> None:
        for node in self.marked:
            node.mark("idle")
        self.marked = []


def run(input: dict, t: Tracer) -> None:
    lists = PersistentList(t, input["values"])
    for operation in input["operations"]:
        name = operation[0]
        if operation[1] >= lists.count():
            t.note(f"There is no v{operation[1]}")
        elif name == "set":
            lists.set(operation[1], operation[2], operation[3])
        elif name == "insert":
            lists.insert(operation[1], operation[2], operation[3])
        elif name == "remove":
            lists.remove(operation[1], operation[2])
        elif name == "push_front":
            lists.insert(operation[1], 0, operation[2])
        elif name == "pop_front":
            lists.remove(operation[1], 0)
        elif name == "get":
            lists.get(operation[1], operation[2])
