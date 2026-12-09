"""Dynamic array: an array that grows by moving into a larger block when its block is full."""

from algoviz import TracedArray, Tracer


class DynamicArray:
    """Values in one contiguous block of memory, with spare slots at the end for values still to come."""

    def __init__(self, t: Tracer, capacity: int, factor: int, add: int, shrink_at: int, largest: int) -> None:
        self.t = t
        # Two regions of memory. The values live in one of them; a move copies them to the other.
        self.blocks: list[TracedArray] = [t.array("block A", [0] * largest), t.array("block B", [0] * largest)]
        self.current = 0
        self.size = 0
        self.capacity = capacity
        self.factor = factor  # multiply the capacity by this when full; 0 to add a fixed number of slots instead
        self.add = add
        self.shrink_at = shrink_at  # halve the block when only one slot in this many is used; 0 for never
        self.copies = 0
        self.blocks[0].extent(0, capacity)
        self.blocks[1].extent(0, 0)

    def append(self, value: int) -> None:
        """Add a value at the end. Usually one write; now and then a move first."""
        if self.size == self.capacity:
            self.t.note(f"The block is full: {self.size} of {self.capacity} slots")
            self._move(self.capacity * self.factor if self.factor > 0 else self.capacity + self.add)
        self.blocks[self.current].set(self.size, value)
        self.size += 1
        self.t.set("size", self.size)

    def pop(self) -> int:
        """Remove and return the last value."""
        block = self.blocks[self.current]
        self.size -= 1
        value = block.get(self.size)
        block.extent(self.size, self.capacity)
        self.t.set("size", self.size)
        if self.shrink_at > 0 and self.capacity > 1 and self.size * self.shrink_at <= self.capacity:
            self.t.note(f"Only {self.size} of {self.capacity} slots are used: move to a smaller block")
            self._move(self.capacity // 2)
        return value

    def get(self, i: int) -> int:
        """The value at position `i`: one read, wherever `i` is."""
        return self.blocks[self.current].get(i)

    def _move(self, capacity: int) -> None:
        """Allocate a block with the new capacity, copy every value across, and free the old block."""
        old = self.blocks[self.current]
        new = self.blocks[1 - self.current]
        new.extent(0, capacity)
        for i in range(self.size):
            new.set(i, old.get(i))
        self.copies += self.size
        old.extent(0, 0)
        self.current = 1 - self.current
        self.capacity = capacity
        self.t.set("capacity", capacity)
        self.t.set("copies", self.copies)

    def to_list(self) -> list[int]:
        """The values in order, untraced."""
        return [self.blocks[self.current].peek(i) for i in range(self.size)]


def largest_capacity(operations: list[list], capacity: int, factor: int, add: int, shrink_at: int) -> int:
    """The largest block the operations will need, found by counting without storing anything."""
    size = 0
    largest = capacity
    for operation in operations:
        if operation[0] == "append":
            if size == capacity:
                capacity = capacity * factor if factor > 0 else capacity + add
                largest = max(largest, capacity)
            size += 1
        elif operation[0] == "pop" and size > 0:
            size -= 1
            if shrink_at > 0 and capacity > 1 and size * shrink_at <= capacity:
                capacity //= 2
    return largest


def run(input: dict, t: Tracer) -> None:
    capacity, factor, add, shrink_at = input["capacity"], input["factor"], input["add"], input["shrink_at"]
    largest = largest_capacity(input["operations"], capacity, factor, add, shrink_at)
    items = DynamicArray(t, capacity, factor, add, shrink_at, largest)
    t.set("size", 0)
    t.set("capacity", capacity)
    t.set("copies", 0)
    for operation in input["operations"]:
        if operation[0] == "append":
            items.append(operation[1])
        elif operation[0] == "pop":
            if items.size > 0:
                items.pop()
        else:
            if operation[1] < items.size:
                items.get(operation[1])
