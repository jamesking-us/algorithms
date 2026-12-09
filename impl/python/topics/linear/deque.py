"""A deque (double-ended queue): values go in and out at both ends of a circular array."""

from algoviz import Tracer


class Deque:
    def __init__(self, t: Tracer, capacity: int) -> None:
        self.t = t
        self.capacity = capacity
        self.items = t.array("items", [0] * capacity)
        self.front = 0  # index of the first value
        self.back = 0  # index of the slot just past the last value
        self.count = 0
        self.items.pointer("front", self.front)
        self.items.pointer("back", self.back)
        self.t.set("count", self.count)

    def push_back(self, value: int) -> bool:
        """Add a value at the back. Refused when every slot is in use."""
        if self.count == self.capacity:
            self.t.note("The deque is full: push refused")
            return False
        self.items.set(self.back, value)
        self.items.mark(self.back, "active")
        self.back = (self.back + 1) % self.capacity
        self.items.pointer("back", self.back)
        self.count += 1
        self.t.set("count", self.count)
        return True

    def push_front(self, value: int) -> bool:
        """Add a value at the front. Refused when every slot is in use."""
        if self.count == self.capacity:
            self.t.note("The deque is full: push refused")
            return False
        self.front = (self.front - 1 + self.capacity) % self.capacity  # before slot 0 comes the last slot
        self.items.pointer("front", self.front)
        self.items.set(self.front, value)
        self.items.mark(self.front, "active")
        self.count += 1
        self.t.set("count", self.count)
        return True

    def pop_front(self) -> int | None:
        """Remove the first value and return it, or None if the deque is empty."""
        if self.count == 0:
            self.t.note("The deque is empty: pop refused")
            return None
        value = self.items.get(self.front)
        self.items.mark(self.front, "idle")
        self.front = (self.front + 1) % self.capacity
        self.items.pointer("front", self.front)
        self.count -= 1
        self.t.set("count", self.count)
        return value

    def pop_back(self) -> int | None:
        """Remove the last value and return it, or None if the deque is empty."""
        if self.count == 0:
            self.t.note("The deque is empty: pop refused")
            return None
        self.back = (self.back - 1 + self.capacity) % self.capacity
        self.items.pointer("back", self.back)
        value = self.items.get(self.back)
        self.items.mark(self.back, "idle")
        self.count -= 1
        self.t.set("count", self.count)
        return value

    def to_list(self) -> list[int]:
        """The values from front to back, untraced."""
        values = self.items.to_list()
        return [values[(self.front + k) % self.capacity] for k in range(self.count)]


def apply(deque: Deque, operation: list) -> None:
    name = operation[0]
    if name == "push_front":
        deque.push_front(operation[1])
    elif name == "push_back":
        deque.push_back(operation[1])
    elif name == "pop_front":
        deque.pop_front()
    elif name == "pop_back":
        deque.pop_back()


def run(input: dict, t: Tracer) -> None:
    deque = Deque(t, input["capacity"])
    for operation in input["operations"]:
        apply(deque, operation)
