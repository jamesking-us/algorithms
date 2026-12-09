"""A static array: a block of slots of fixed capacity, of which the first `size` hold values."""

from algoviz import Tracer


class StaticArray:
    def __init__(self, t: Tracer, capacity: int, values: list[int]) -> None:
        self.t = t
        self.items = t.array("items", values + [0] * (capacity - len(values)))
        self.size = len(values)
        self.items.range("in use", 0, self.size - 1)
        self.t.set("size", self.size)

    def get(self, index: int) -> int | None:
        """Return the value at an index, or None if no value is there. One step, wherever it is."""
        if index < 0 or index >= self.size:
            self.t.note(f"Index {index} is out of range: get refused")
            return None
        return self.items.get(index)

    def insert(self, index: int, value: int) -> bool:
        """Insert a value at an index. Every value from there on moves one slot right."""
        if self.size == self.items.size():
            self.t.note("The array is full: insert refused")
            return False
        if index < 0 or index > self.size:
            self.t.note(f"Index {index} is out of range: insert refused")
            return False
        self.items.pointer("index", index)
        for i in range(self.size, index, -1):  # from the right, so nothing is overwritten
            moved = self.items.get(i - 1)
            self.items.set(i, moved)
        self.items.set(index, value)
        self.size += 1
        self.items.range("in use", 0, self.size - 1)
        self.t.set("size", self.size)
        self.items.pointer("index", -1)
        return True

    def remove(self, index: int) -> int | None:
        """Remove the value at an index and return it. Every value after it moves one slot left."""
        if index < 0 or index >= self.size:
            self.t.note(f"Index {index} is out of range: remove refused")
            return None
        self.items.pointer("index", index)
        removed = self.items.get(index)
        for i in range(index, self.size - 1):
            moved = self.items.get(i + 1)
            self.items.set(i, moved)
        self.size -= 1  # the last slot keeps its old value, but it is no longer in use
        self.items.range("in use", 0, self.size - 1)
        self.t.set("size", self.size)
        self.items.pointer("index", -1)
        return removed

    def to_list(self) -> list[int]:
        """The values in use, in order, untraced."""
        return self.items.to_list()[: self.size]


def apply(array: StaticArray, operation: list) -> None:
    name = operation[0]
    if name == "get":
        array.get(operation[1])
    elif name == "insert":
        array.insert(operation[1], operation[2])
    elif name == "remove":
        array.remove(operation[1])


def run(input: dict, t: Tracer) -> None:
    array = StaticArray(t, input["capacity"], input["values"])
    for operation in input["operations"]:
        apply(array, operation)
