"""A singly linked list: nodes that each hold a value and a link to the next node."""

from algoviz import TracedNode, Tracer


class SinglyLinkedList:
    def __init__(self, t: Tracer) -> None:
        self.nodes = t.nodes("list", layout="list")
        self.head: TracedNode | None = None
        self.tail: TracedNode | None = None

    def push_front(self, value: int) -> None:
        """Add a value at the head. Constant time."""
        node = self.nodes.create(value)
        node.next = self.head
        self.head = node
        self.nodes.pointer("head", self.head)
        if self.tail is None:
            self.tail = node
            self.nodes.pointer("tail", self.tail)

    def push_back(self, value: int) -> None:
        """Add a value at the tail. Constant time, because the list remembers its tail."""
        node = self.nodes.create(value)
        if self.tail is None:
            self.head = node
            self.nodes.pointer("head", self.head)
        else:
            self.tail.next = node
        self.tail = node
        self.nodes.pointer("tail", self.tail)

    def find(self, value: int) -> TracedNode | None:
        """Return the first node holding the value, or None. Walks from the head."""
        cur = self.head
        self.nodes.pointer("cur", cur)
        while cur is not None and cur.value != value:
            cur = cur.next
            self.nodes.pointer("cur", cur)
        self.nodes.drop("cur")
        return cur

    def insert_after(self, target: int, value: int) -> bool:
        """Insert a value just after the first node holding `target`."""
        node = self.find(target)
        if node is None:
            return False
        fresh = self.nodes.create(value)
        fresh.next = node.next  # first, so the rest of the list is never lost
        node.next = fresh
        if self.tail is node:
            self.tail = fresh
            self.nodes.pointer("tail", self.tail)
        return True

    def remove(self, value: int) -> bool:
        """Unlink and release the first node holding the value."""
        prev = None
        cur = self.head
        self.nodes.pointer("cur", cur)
        while cur is not None and cur.value != value:
            prev = cur
            cur = cur.next
            self.nodes.pointer("prev", prev)
            self.nodes.pointer("cur", cur)
        if cur is not None:
            if prev is None:
                self.head = cur.next
                self.nodes.pointer("head", self.head)
            else:
                prev.next = cur.next
            if self.tail is cur:
                self.tail = prev
                self.nodes.pointer("tail", self.tail)
            self.nodes.free(cur)
        self.nodes.drop("prev")
        self.nodes.drop("cur")
        return cur is not None

    def reverse(self) -> None:
        """Reverse the list in place by turning every link around."""
        prev = None
        cur = self.head
        self.tail = self.head
        self.nodes.pointer("tail", self.tail)
        while cur is not None:
            self.nodes.pointer("prev", prev)
            self.nodes.pointer("cur", cur)
            following = cur.next
            cur.next = prev
            prev = cur
            cur = following
        self.head = prev
        self.nodes.pointer("head", self.head)
        self.nodes.drop("prev")
        self.nodes.drop("cur")

    def to_list(self) -> list[int]:
        """The values from head to tail, untraced."""
        values = []
        node = self.head
        while node is not None:
            values.append(node.peek())
            node = node.next
        return values


def apply(items: SinglyLinkedList, operation: list) -> None:
    name = operation[0]
    if name == "push_front":
        items.push_front(operation[1])
    elif name == "push_back":
        items.push_back(operation[1])
    elif name == "find":
        items.find(operation[1])
    elif name == "insert_after":
        items.insert_after(operation[1], operation[2])
    elif name == "remove":
        items.remove(operation[1])
    elif name == "reverse":
        items.reverse()


def run(input: dict, t: Tracer) -> None:
    items = SinglyLinkedList(t)
    for operation in input["operations"]:
        apply(items, operation)
