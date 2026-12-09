"""Unrolled linked list: a linked list whose nodes each hold a small array of values. A full node
splits in two when a value is inserted into it; a node less than half full after a deletion borrows
from or merges with the next one."""

from algoviz import TracedNode, Tracer


def _spell(values: list[int]) -> str:
    """A node's values as its note shows them."""
    return " ".join(str(value) for value in values)


class UnrolledLinkedList:
    """Nodes in a chain, each holding between capacity // 2 and capacity values in order.

    Only the last node may hold fewer. A node is drawn as its count, the number of values it holds,
    with the values themselves in its note: the count is what a search reads to skip the node.
    """

    def __init__(self, t: Tracer, capacity: int) -> None:
        self.t = t
        self.capacity = capacity
        self.half = capacity // 2  # the fewest values a node other than the last should hold
        self.nodes = t.nodes("list", "list")
        self.values: list[list[int]] = []  # values[node.id]: the array the node holds
        self.head: TracedNode | None = None
        self.size = 0

    def _create(self, values: list[int]) -> TracedNode:
        """A new node holding `values`, not yet linked in."""
        node = self.nodes.create(len(values))
        self.values.append(list(values))
        node.note(_spell(values))
        return node

    def _store(self, node: TracedNode, values: list[int]) -> None:
        """Replace the values `node` holds, and its count."""
        self.values[node.id] = list(values)
        node.value = len(values)
        node.note(_spell(values))

    def _find(self, index: int) -> tuple[TracedNode | None, TracedNode, int]:
        """The node that holds position `index`, the node before it, and the position inside it.

        Whole nodes are skipped by their counts: no value in them is read. An index equal to the
        size finds the end of the last node.
        """
        before = None
        node = self.head
        self.nodes.pointer("cur", node)
        count = node.value
        while index > count or (index == count and node.next is not None):
            index -= count
            before = node
            node = node.next
            self.nodes.pointer("cur", node)
            self.t.set("index", index)
            count = node.value
        return before, node, index

    def insert(self, index: int, value: int) -> None:
        """Put `value` in at position `index`, splitting the node first if it is full."""
        self.t.set("index", index)
        if self.head is None:
            self.head = self._create([value])
            self.nodes.pointer("head", self.head)
            self.size += 1
            return
        _, node, i = self._find(index)
        if len(self.values[node.id]) == self.capacity:
            # Full: the upper half of its values moves to a new node after it.
            full = self.values[node.id]
            new = self._create(full[self.half :])
            new.next = node.next
            node.next = new
            self._store(node, full[: self.half])
            if i > self.half:
                node = new
                i -= self.half
                self.nodes.pointer("cur", node)
        values = list(self.values[node.id])
        values.insert(i, value)
        self._store(node, values)
        self.size += 1
        self.nodes.drop("cur")

    def remove(self, index: int) -> int:
        """Take out the value at position `index`. A node left less than half full borrows a value from
        the next node, or, if that one has none to spare, takes all of its values and frees it."""
        self.t.set("index", index)
        before, node, i = self._find(index)
        values = list(self.values[node.id])
        value = values.pop(i)
        self._store(node, values)
        self.size -= 1
        following = node.next
        if len(values) < self.half and following is not None:
            more = self.values[following.id]
            if len(more) > self.half:
                # Borrow: the next node's first value moves to the end of this one.
                self._store(node, values + more[:1])
                self._store(following, more[1:])
            else:
                # Merge: both fit in one node.
                self._store(node, values + more)
                node.next = following.next
                self.nodes.free(following)
        elif len(values) == 0:
            # The last node is empty: unlink it.
            if before is None:
                self.head = None
                self.nodes.pointer("head", None)
            else:
                before.next = None
            self.nodes.free(node)
        self.nodes.drop("cur")
        return value

    def get(self, index: int) -> int:
        """The value at position `index`: skip whole nodes, then look inside one."""
        self.t.set("index", index)
        _, node, i = self._find(index)
        value = self.values[node.id][i]
        self.nodes.drop("cur")
        return value

    def to_list(self) -> list[int]:
        """Every value in order, untraced."""
        values = []
        node = self.head
        while node is not None:
            values.extend(self.values[node.id])
            node = node.next
        return values


def run(input: dict, t: Tracer) -> None:
    items = UnrolledLinkedList(t, input["capacity"])
    t.set("size", 0)
    for operation in input["operations"]:
        name = operation[0]
        if name == "append":
            items.insert(items.size, operation[1])
        elif name == "insert":
            items.insert(min(operation[1], items.size), operation[2])
        elif name == "remove":
            if operation[1] < items.size:
                items.remove(operation[1])
        elif operation[1] < items.size:
            value = items.get(operation[1])
            t.note(f"Position {operation[1]} holds {value}")
        t.set("size", items.size)
