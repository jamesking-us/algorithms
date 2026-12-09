"""A doubly linked list: nodes that each hold a value and links to both neighbours."""

from algoviz import TracedNode, Tracer


class DoublyLinkedList:
    def __init__(self, t: Tracer) -> None:
        self.t = t
        self.nodes = t.nodes("list", layout="list")
        self.head: TracedNode | None = None
        self.tail: TracedNode | None = None

    def push_front(self, value: int) -> None:
        """Add a value at the head. Constant time."""
        node = self.nodes.create(value)
        if self.head is None:
            self.tail = node
            self.nodes.pointer("tail", self.tail)
        else:
            node.next = self.head  # the new node's own link first
            self.head.prev = node
        self.head = node
        self.nodes.pointer("head", self.head)

    def push_back(self, value: int) -> None:
        """Add a value at the tail. Constant time."""
        node = self.nodes.create(value)
        if self.tail is None:
            self.head = node
            self.nodes.pointer("head", self.head)
        else:
            node.prev = self.tail  # the new node's own link first
            self.tail.next = node
        self.tail = node
        self.nodes.pointer("tail", self.tail)

    def pop_front(self) -> int | None:
        """Remove the head and return its value, or None if the list is empty. Constant time."""
        node = self.head
        if node is None:
            self.t.note("The list is empty: nothing to pop")
            return None
        value = node.value
        self.unlink(node)
        return value

    def pop_back(self) -> int | None:
        """Remove the tail and return its value, or None if the list is empty. Constant time."""
        node = self.tail
        if node is None:
            self.t.note("The list is empty: nothing to pop")
            return None
        value = node.value
        self.unlink(node)
        return value

    def find(self, value: int) -> TracedNode | None:
        """Walk from the head to the first node holding the value. Leaves `cur` showing."""
        cur = self.head
        self.nodes.pointer("cur", cur)
        while cur is not None and cur.value != value:
            cur = cur.next
            self.nodes.pointer("cur", cur)
        return cur

    def insert_after(self, target: int, value: int) -> bool:
        """Insert a value just after the first node holding `target`."""
        node = self.find(target)
        if node is not None:
            fresh = self.nodes.create(value)
            after = node.next
            fresh.prev = node  # the new node's two links first:
            fresh.next = after  # so far nothing in the list has changed
            node.next = fresh
            if after is None:
                self.tail = fresh
                self.nodes.pointer("tail", self.tail)
            else:
                after.prev = fresh
        self.nodes.drop("cur")
        return node is not None

    def remove(self, value: int) -> bool:
        """Unlink and release the first node holding the value."""
        node = self.find(value)
        if node is not None:
            self.unlink(node)
        self.nodes.drop("cur")
        return node is not None

    def unlink(self, node: TracedNode) -> None:
        """Take a node out of the list. It knows both neighbours, so nothing is searched for."""
        before = node.prev
        after = node.next
        if before is None:
            self.head = after
            self.nodes.pointer("head", self.head)
        else:
            before.next = after
        if after is None:
            self.tail = before
            self.nodes.pointer("tail", self.tail)
        else:
            after.prev = before
        self.nodes.free(node)

    def to_list(self) -> list[int]:
        """The values from head to tail, untraced."""
        values = []
        node = self.head
        while node is not None:
            values.append(node.peek())
            node = node.next
        return values


def apply(items: DoublyLinkedList, operation: list) -> None:
    name = operation[0]
    if name == "push_front":
        items.push_front(operation[1])
    elif name == "push_back":
        items.push_back(operation[1])
    elif name == "pop_front":
        items.pop_front()
    elif name == "pop_back":
        items.pop_back()
    elif name == "insert_after":
        items.insert_after(operation[1], operation[2])
    elif name == "remove":
        items.remove(operation[1])


def run(input: dict, t: Tracer) -> None:
    items = DoublyLinkedList(t)
    for operation in input["operations"]:
        apply(items, operation)
