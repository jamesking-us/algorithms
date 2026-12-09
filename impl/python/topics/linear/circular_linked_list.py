"""A circular linked list: the last node links back to the first, so the list has no end."""

from algoviz import TracedList, TracedNode, Tracer


class CircularLinkedList:
    """A ring of nodes known by its tail. The head is the node after the tail, one step away."""

    def __init__(self, t: Tracer) -> None:
        self.t = t
        self.nodes = t.nodes("ring", layout="list")
        self.tail: TracedNode | None = None
        self.size = 0

    def push_front(self, value: int) -> None:
        """Add a value before the head: the new node goes in after the tail."""
        node = self.nodes.create(value)
        if self.tail is None:
            node.next = node  # one node alone links to itself
            self.tail = node
            self.nodes.pointer("tail", self.tail)
        else:
            node.next = self.tail.next
            self.tail.next = node
        self.size += 1

    def push_back(self, value: int) -> None:
        """Add a value after the tail: the same two links as push_front, and then the tail moves on to it."""
        self.push_front(value)
        self.tail = self.tail.next
        self.nodes.pointer("tail", self.tail)

    def rotate(self) -> None:
        """Make the head the tail. Nothing is relinked: only the tail moves one step."""
        if self.tail is not None:
            self.tail = self.tail.next
            self.nodes.pointer("tail", self.tail)

    def remove_after(self, prev: TracedNode) -> int:
        """Unlink the node after `prev` and return its value."""
        target = prev.next
        value = target.value
        if target is prev:
            self.tail = None
            self.nodes.pointer("tail", None)
        else:
            prev.next = target.next
            if target is self.tail:
                self.tail = prev
                self.nodes.pointer("tail", self.tail)
        self.nodes.free(target)
        self.size -= 1
        return value

    def pop_front(self) -> int | None:
        """Remove and return the head's value, or None if the ring is empty."""
        if self.tail is None:
            return None
        return self.remove_after(self.tail)

    def to_list(self) -> list[int]:
        """The values from head to tail, untraced."""
        values: list[int] = []
        if self.tail is not None:
            node = self.tail.next
            while True:
                values.append(node.peek())
                if node is self.tail:
                    break
                node = node.next
        return values


def josephus(ring: CircularLinkedList, step: int, out: TracedList) -> int | None:
    """Count round the ring and remove every `step`-th node until one is left. Returns the survivor's value."""
    if ring.tail is None:
        return None
    prev = ring.tail
    while ring.size > 1:
        for _ in range(step - 1):
            prev = prev.next
            ring.nodes.pointer("prev", prev)
        out.append(ring.remove_after(prev))
    ring.nodes.drop("prev")
    return ring.tail.value


def run(input: dict, t: Tracer) -> None:
    ring = CircularLinkedList(t)
    for value in input["values"]:
        ring.push_back(value)
    out: TracedList | None = None
    for operation in input["operations"]:
        name = operation[0]
        if name == "push_front":
            ring.push_front(operation[1])
        elif name == "push_back":
            ring.push_back(operation[1])
        elif name == "rotate":
            ring.rotate()
        elif name == "pop_front":
            ring.pop_front()
        elif name == "josephus":
            if out is None:
                out = t.list("removed")
            survivor = josephus(ring, operation[1], out)
            if survivor is not None:
                t.set("survivor", survivor)
