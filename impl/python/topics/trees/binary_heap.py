"""A binary min-heap: a complete binary tree in an array, with the smallest value at the root."""

from algoviz import Tracer


class BinaryHeap:
    """A min-heap of integers with a fixed capacity. The children of items[i] are items[2i+1] and items[2i+2]."""

    def __init__(self, t: Tracer, capacity: int, values: list[int] = ()) -> None:
        """Start with the given values, in any order, and arrange them as a heap."""
        self.t = t
        self.capacity = capacity
        self.size = len(values)
        self.items = t.array("items", list(values) + [0] * (capacity - self.size), layout="heap")
        self.items.range("heap", 0, self.size - 1)
        self.t.set("size", self.size)
        if self.size > 1:
            self._heapify()

    def _heapify(self) -> None:
        """Floyd's construction: sift down every parent, from the last one back to the root."""
        self.t.note("Heapify: sift down every parent, from the last one back to the root")
        for i in range(self.size // 2 - 1, -1, -1):
            self._sift_down(i)

    def insert(self, value: int) -> bool:
        """Add a value in the next free slot and let it rise. Refused when the heap is full."""
        if self.size == self.capacity:
            self.t.note("The heap is full: insert refused")
            return False
        self.items.set(self.size, value)
        self.size += 1
        self.items.range("heap", 0, self.size - 1)
        self.t.set("size", self.size)
        self._sift_up(self.size - 1)
        return True

    def peek(self) -> int | None:
        """The smallest value, which stays in the heap, or None if the heap is empty."""
        if self.size == 0:
            self.t.note("The heap is empty: nothing to peek at")
            return None
        return self.items.get(0)

    def extract_min(self) -> int | None:
        """Remove and return the smallest value, or None if the heap is empty."""
        if self.size == 0:
            self.t.note("The heap is empty: extract_min refused")
            return None
        smallest = self.items.get(0)
        self.t.set("extracted", smallest)
        last = self.size - 1
        if last > 0:
            self.items.swap(0, last)  # the last leaf takes the root's place
        self.size -= 1
        self.items.range("heap", 0, self.size - 1)
        self.items.set(last, 0)
        self.t.set("size", self.size)
        self._sift_down(0)
        return smallest

    def _sift_up(self, i: int) -> None:
        """Let items[i] rise while it is smaller than its parent, items[(i-1)/2]."""
        while i > 0:
            parent = (i - 1) // 2
            if not self.items.less(i, parent):
                break
            self.items.swap(i, parent)
            i = parent

    def _sift_down(self, i: int) -> None:
        """Let items[i] sink until neither child is smaller."""
        while 2 * i + 1 < self.size:
            child = 2 * i + 1
            if child + 1 < self.size and self.items.less(child + 1, child):
                child += 1  # the smaller of the two children
            if not self.items.less(child, i):
                break
            self.items.swap(i, child)
            i = child

    def to_list(self) -> list[int]:
        """The values in array order, untraced."""
        return self.items.to_list()[: self.size]


def apply(heap: BinaryHeap, operation: list) -> None:
    name = operation[0]
    if name == "insert":
        heap.insert(operation[1])
    elif name == "extract_min":
        heap.extract_min()
    elif name == "peek":
        heap.peek()


def run(input: dict, t: Tracer) -> None:
    heap = BinaryHeap(t, input["capacity"], input["values"])
    for operation in input["operations"]:
        apply(heap, operation)
