"""A d-ary min-heap: a complete tree in an array in which every node has up to d children."""

from algoviz import TracedNode, Tracer


class DAryHeap:
    """A min-heap of integers with a fixed capacity. The children of items[i] are items[d*i+1] to items[d*i+d].

    The array is the heap. The tree below it draws the same values in the same places, so
    that the shape is visible: node i of the tree always shows items[i].
    """

    def __init__(self, t: Tracer, d: int, capacity: int, values: list[int] = ()) -> None:
        """Start with the given values, in any order, and arrange them as a heap."""
        self.t = t
        self.d = d
        self.capacity = capacity
        self.size = len(values)
        self.items = t.array("items", list(values) + [0] * (capacity - self.size))
        self.tree = t.nodes("tree", layout="tree")
        self.shown: list[TracedNode] = []  # the tree node that shows each slot
        self.items.extent(self.size, capacity)
        self.items.range("heap", 0, self.size - 1)
        for i in range(self.size):
            self.grow(i)
        self.show_size()
        if self.size > 1:
            self.heapify()

    def parent(self, i: int) -> int:
        return (i - 1) // self.d

    def first_child(self, i: int) -> int:
        return self.d * i + 1

    def heapify(self) -> None:
        """Floyd's construction: sift down every parent, from the last one back to the root."""
        self.t.note("Heapify: sift down every parent, from the last one back to the root")
        for i in range(self.parent(self.size - 1), -1, -1):
            self.sift_down(i)

    def insert(self, value: int) -> bool:
        """Add a value in the next free slot and let it rise. Refused when the heap is full."""
        if self.size == self.capacity:
            self.t.note("The heap is full: insert refused")
            return False
        self.items.set(self.size, value)
        self.grow(self.size)
        self.size += 1
        self.items.range("heap", 0, self.size - 1)
        self.show_size()
        self.sift_up(self.size - 1)
        return True

    def extract_min(self) -> int | None:
        """Remove and return the smallest value, or None if the heap is empty."""
        if self.size == 0:
            self.t.note("The heap is empty: extract_min refused")
            return None
        smallest = self.items.get(0)
        self.t.set("extracted", smallest)
        last = self.size - 1
        if last > 0:
            self.exchange(0, last)  # the last leaf takes the root's place
        self.size -= 1
        self.items.extent(self.size, self.capacity)
        self.items.range("heap", 0, self.size - 1)
        self.shrink(last)
        self.show_size()
        self.sift_down(0)
        return smallest

    def sift_up(self, i: int) -> None:
        """Let items[i] rise while it is smaller than its parent."""
        while i > 0:
            parent = self.parent(i)
            if not self.items.less(i, parent):
                break
            self.exchange(i, parent)
            i = parent

    def sift_down(self, i: int) -> None:
        """Let items[i] sink until none of its children is smaller. Finding the smallest child takes d - 1 comparisons."""
        while self.first_child(i) < self.size:
            first = self.first_child(i)
            last = min(first + self.d, self.size) - 1
            self.items.range("children", first, last)
            best = first
            for child in range(first + 1, last + 1):
                if self.items.less(child, best):
                    best = child
            if not self.items.less(best, i):
                break
            self.exchange(i, best)
            i = best
        self.items.range("children", 1, 0)

    def exchange(self, i: int, j: int) -> None:
        """Swap two slots of the array, and the two values the tree shows for them."""
        self.items.swap(i, j)
        self.shown[i].value = self.items.peek(i)
        self.shown[j].value = self.items.peek(j)

    def grow(self, i: int) -> None:
        """Draw slot i in the tree, as the last child of its parent."""
        node = self.tree.create(self.items.peek(i))
        node.note(f"[{i}]")
        self.shown.append(node)
        if i > 0:
            above = self.shown[self.parent(i)]
            above.set_children(above.children() + [node])

    def shrink(self, i: int) -> None:
        """Take slot i, the last one, out of the tree."""
        node = self.shown.pop()
        if i > 0:
            above = self.shown[self.parent(i)]
            above.set_children(above.children()[:-1])
        self.tree.free(node)

    def show_size(self) -> None:
        """The size, and the number of levels the tree needs for it."""
        self.t.set("size", self.size)
        levels = 0
        full = 0  # how many slots the first `levels` levels hold
        width = 1
        while full < self.size:
            full += width
            width *= self.d
            levels += 1
        self.t.set("levels", levels)

    def to_list(self) -> list[int]:
        """The values in array order, untraced."""
        return self.items.to_list()[: self.size]


def run(input: dict, t: Tracer) -> None:
    t.set("d", input["d"])
    heap = DAryHeap(t, input["d"], input["capacity"], input["values"])
    for operation in input["operations"]:
        if operation[0] == "insert":
            heap.insert(operation[1])
        elif operation[0] == "extract_min":
            heap.extract_min()
