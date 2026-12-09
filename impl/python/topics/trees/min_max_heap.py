"""A min-max heap: a binary heap whose levels alternate between min and max, so that both the smallest and the largest value are at hand."""

from algoviz import Tracer


def is_min_level(i: int) -> bool:
    """Whether items[i] is on a min level: the root's level, then every second level below it."""
    level = 0
    while i > 0:
        i = (i - 1) // 2
        level += 1
    return level % 2 == 0


class MinMaxHeap:
    """A min-max heap of integers with a fixed capacity, stored as a binary heap is.

    Every value on a min level (depth 0, 2, 4...) is the smallest in its subtree; every value
    on a max level (depth 1, 3, 5...) is the largest in its subtree. So the smallest value is
    the root and the largest is one of the root's two children.
    """

    def __init__(self, t: Tracer, capacity: int) -> None:
        self.t = t
        self.capacity = capacity
        self.size = 0
        self.items = t.array("items", [0] * capacity, layout="heap")
        self.items.range("heap", 0, -1)
        self.t.set("size", 0)

    def insert(self, value: int) -> bool:
        """Add a value in the next free slot and let it rise among the min or the max levels. Refused when full."""
        if self.size == self.capacity:
            self.t.note("The heap is full: insert refused")
            return False
        i = self.size
        self.items.set(i, value)
        self.size += 1
        self.items.range("heap", 0, self.size - 1)
        self.t.set("size", self.size)
        self._push_up(i)
        return True

    def _push_up(self, i: int) -> None:
        """Compare the new value with its parent once to learn which kind of level it belongs to, then climb by grandparents."""
        if i == 0:
            return
        parent = (i - 1) // 2
        if is_min_level(i):
            if self.items.less(parent, i):
                self.t.note("Larger than its parent, a max node: swap, then climb the max levels by grandparents")
                self.items.swap(i, parent)
                self._push_up_max(parent)
            else:
                self.t.note("Not larger than its parent, a max node: climb the min levels by grandparents")
                self._push_up_min(i)
        else:
            if self.items.less(i, parent):
                self.t.note("Smaller than its parent, a min node: swap, then climb the min levels by grandparents")
                self.items.swap(i, parent)
                self._push_up_min(parent)
            else:
                self.t.note("Not smaller than its parent, a min node: climb the max levels by grandparents")
                self._push_up_max(i)

    def _push_up_min(self, i: int) -> None:
        """Rise two levels at a time while smaller than the grandparent."""
        while i > 2:
            grandparent = ((i - 1) // 2 - 1) // 2
            if not self.items.less(i, grandparent):
                break
            self.items.swap(i, grandparent)
            i = grandparent

    def _push_up_max(self, i: int) -> None:
        """Rise two levels at a time while larger than the grandparent."""
        while i > 2:
            grandparent = ((i - 1) // 2 - 1) // 2
            if not self.items.less(grandparent, i):
                break
            self.items.swap(i, grandparent)
            i = grandparent

    def delete_min(self) -> int | None:
        """Remove and return the smallest value, the root; None if the heap is empty."""
        if self.size == 0:
            self.t.note("The heap is empty: delete_min refused")
            return None
        self.t.note("The smallest value is the root")
        return self._remove_at(0, "min")

    def delete_max(self) -> int | None:
        """Remove and return the largest value, the larger child of the root; None if the heap is empty."""
        if self.size == 0:
            self.t.note("The heap is empty: delete_max refused")
            return None
        at = 0
        if self.size == 2:
            at = 1
        elif self.size > 2:
            at = 2 if self.items.less(1, 2) else 1
        self.t.note("The largest value is the larger child of the root" if at > 0 else "One value: it is the largest too")
        return self._remove_at(at, "max")

    def _remove_at(self, at: int, which: str) -> int:
        """Take items[at] out: the last leaf takes its place and sinks."""
        self.items.mark(at, "target")
        removed = self.items.get(at)
        self.t.set(which, removed)
        last = self.size - 1
        if at != last:
            self.items.swap(at, last)  # the last leaf takes the removed value's place
        self.size -= 1
        self.items.range("heap", 0, self.size - 1)
        self.items.set(last, 0)
        self.items.mark(at, "idle")
        self.t.set("size", self.size)
        if at < self.size:
            self._push_down(at)
        return removed

    def _push_down(self, i: int) -> None:
        if is_min_level(i):
            self._push_down_min(i)
        else:
            self._push_down_max(i)

    def _push_down_min(self, i: int) -> None:
        """Sink on the min levels: swap with the smallest child or grandchild while it is smaller."""
        while 2 * i + 1 < self.size:
            m = self._extreme_below(i, smallest=True)
            if m > 2 * i + 2:  # a grandchild
                if not self.items.less(m, i):
                    break
                self.items.swap(m, i)
                parent = (m - 1) // 2
                if self.items.less(parent, m):  # it may now be larger than the max level between them
                    self.items.swap(m, parent)
                i = m
            else:  # a child, on a max level: the value has no grandchildren to pass
                if self.items.less(m, i):
                    self.items.swap(m, i)
                break

    def _push_down_max(self, i: int) -> None:
        """Sink on the max levels: swap with the largest child or grandchild while it is larger."""
        while 2 * i + 1 < self.size:
            m = self._extreme_below(i, smallest=False)
            if m > 2 * i + 2:  # a grandchild
                if not self.items.less(i, m):
                    break
                self.items.swap(m, i)
                parent = (m - 1) // 2
                if self.items.less(m, parent):  # it may now be smaller than the min level between them
                    self.items.swap(m, parent)
                i = m
            else:  # a child, on a min level
                if self.items.less(i, m):
                    self.items.swap(m, i)
                break

    def _extreme_below(self, i: int, smallest: bool) -> int:
        """The index of the smallest (or largest) of the children and grandchildren of items[i]."""
        first_child = 2 * i + 1
        candidates = [first_child, first_child + 1, 2 * first_child + 1, 2 * first_child + 2,
                      2 * first_child + 3, 2 * first_child + 4]
        best = first_child
        for c in candidates[1:]:
            if c >= self.size:
                break
            if self.items.less(c, best) if smallest else self.items.less(best, c):
                best = c
        return best

    def to_list(self) -> list[int]:
        """The values in array order, untraced."""
        return self.items.to_list()[: self.size]


def apply(heap: MinMaxHeap, operation: list) -> None:
    name = operation[0]
    if name == "insert":
        heap.insert(operation[1])
    elif name == "delete_min":
        heap.delete_min()
    elif name == "delete_max":
        heap.delete_max()


def run(input: dict, t: Tracer) -> None:
    heap = MinMaxHeap(t, input["capacity"])
    for operation in input["operations"]:
        apply(heap, operation)
