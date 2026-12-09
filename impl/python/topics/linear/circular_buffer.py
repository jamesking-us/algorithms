"""A circular buffer: a queue in a fixed array whose two ends wrap around to the start."""

from algoviz import Tracer


class CircularBuffer:
    def __init__(self, t: Tracer, capacity: int) -> None:
        self.t = t
        self.capacity = capacity
        self.items = t.array("items", [0] * capacity)
        self.head = 0  # index of the oldest value: the next to leave
        self.tail = 0  # index of the slot the next value goes into
        self.count = 0
        self.items.pointer("head", self.head)
        self.items.pointer("tail", self.tail)
        self.t.set("count", self.count)

    def enqueue(self, value: int) -> bool:
        """Store a value at the tail. Refused when every slot is in use."""
        if self.count == self.capacity:
            self.t.note("The buffer is full: enqueue refused")
            return False
        self.items.set(self.tail, value)
        self.items.mark(self.tail, "active")
        self.tail = (self.tail + 1) % self.capacity  # past the last slot comes slot 0
        self.items.pointer("tail", self.tail)
        self.count += 1
        self.t.set("count", self.count)
        return True

    def dequeue(self) -> int | None:
        """Take the oldest value from the head and return it, or None if the buffer is empty."""
        if self.count == 0:
            self.t.note("The buffer is empty: dequeue refused")
            return None
        value = self.items.get(self.head)
        self.items.mark(self.head, "idle")
        self.head = (self.head + 1) % self.capacity
        self.items.pointer("head", self.head)
        self.count -= 1
        self.t.set("count", self.count)
        return value

    def to_list(self) -> list[int]:
        """The values from oldest to newest, untraced."""
        values = self.items.to_list()
        return [values[(self.head + k) % self.capacity] for k in range(self.count)]


def apply(buffer: CircularBuffer, operation: list) -> None:
    name = operation[0]
    if name == "enqueue":
        buffer.enqueue(operation[1])
    elif name == "dequeue":
        buffer.dequeue()


def run(input: dict, t: Tracer) -> None:
    buffer = CircularBuffer(t, input["capacity"])
    for operation in input["operations"]:
        apply(buffer, operation)
