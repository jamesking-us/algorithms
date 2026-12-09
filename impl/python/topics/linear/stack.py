"""A stack: last in, first out. Built on an array of fixed capacity."""

from algoviz import Tracer


class Stack:
    def __init__(self, t: Tracer, capacity: int) -> None:
        self.t = t
        self.items = t.array("items", [0] * capacity)
        self.top = -1  # index of the newest value; -1 when the stack is empty

    def push(self, value: int) -> bool:
        """Put a value on top. Refused when every slot is in use."""
        if self.top == self.items.size() - 1:
            self.t.note("The stack is full: push refused")
            return False
        self.top += 1
        self.items.pointer("top", self.top)
        self.items.set(self.top, value)
        self.items.range("in use", 0, self.top)
        return True

    def pop(self) -> int | None:
        """Take the top value off and return it, or None if the stack is empty."""
        if self.top == -1:
            self.t.note("The stack is empty: pop refused")
            return None
        value = self.items.get(self.top)
        self.top -= 1  # the value stays in its slot, but the slot is no longer in use
        self.items.pointer("top", self.top)
        self.items.range("in use", 0, self.top)
        return value

    def peek(self) -> int | None:
        """Return the top value without removing it, or None if the stack is empty."""
        if self.top == -1:
            self.t.note("The stack is empty: nothing to peek at")
            return None
        return self.items.get(self.top)

    def to_list(self) -> list[int]:
        """The values from bottom to top, untraced."""
        return self.items.to_list()[: self.top + 1]


def apply(stack: Stack, operation: list) -> None:
    name = operation[0]
    if name == "push":
        stack.push(operation[1])
    elif name == "pop":
        stack.pop()
    elif name == "peek":
        stack.peek()


def run(input: dict, t: Tracer) -> None:
    stack = Stack(t, input["capacity"])
    for operation in input["operations"]:
        apply(stack, operation)
