"""A queue: first in, first out. Built on singly linked nodes, it never fills up."""

from algoviz import TracedNode, Tracer


class Queue:
    def __init__(self, t: Tracer) -> None:
        self.t = t
        self.nodes = t.nodes("list", layout="list")
        self.front: TracedNode | None = None  # the oldest value: the next to leave
        self.back: TracedNode | None = None  # the newest value

    def enqueue(self, value: int) -> None:
        """Add a value at the back. Constant time."""
        node = self.nodes.create(value)
        if self.back is None:
            self.front = node
            self.nodes.pointer("front", self.front)
        else:
            self.back.next = node
        self.back = node
        self.nodes.pointer("back", self.back)

    def dequeue(self) -> int | None:
        """Remove the value at the front and return it, or None if the queue is empty."""
        node = self.front
        if node is None:
            self.t.note("The queue is empty: dequeue refused")
            return None
        value = node.value
        self.front = node.next
        self.nodes.pointer("front", self.front)
        if self.front is None:
            self.back = None
            self.nodes.pointer("back", self.back)
        self.nodes.free(node)
        return value

    def peek(self) -> int | None:
        """Return the value at the front without removing it, or None if the queue is empty."""
        if self.front is None:
            self.t.note("The queue is empty: nothing to peek at")
            return None
        return self.front.value

    def to_list(self) -> list[int]:
        """The values from front to back, untraced."""
        values = []
        node = self.front
        while node is not None:
            values.append(node.peek())
            node = node.next
        return values


def apply(queue: Queue, operation: list) -> None:
    name = operation[0]
    if name == "enqueue":
        queue.enqueue(operation[1])
    elif name == "dequeue":
        queue.dequeue()
    elif name == "peek":
        queue.peek()


def run(input: dict, t: Tracer) -> None:
    queue = Queue(t)
    for operation in input["operations"]:
        apply(queue, operation)
