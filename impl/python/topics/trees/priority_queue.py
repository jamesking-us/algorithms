"""A priority queue: items wait with a priority, and the one whose priority comes first is the next out."""

from algoviz import Tracer


class PriorityQueue:
    """Items, numbered from 0, each waiting with a priority, on a binary heap of fixed capacity.

    Slot i of the heap holds priority[i] and, beside it, the item it belongs to, item_at[i].
    position[item] is the slot an item is in, or -1: it is what lets change_priority find an item.
    """

    def __init__(self, t: Tracer, capacity: int, highest_first: bool, item_limit: int) -> None:
        """An empty queue for items 0..item_limit-1. The highest priority is served first, or the lowest."""
        self.t = t
        self.capacity = capacity
        self.highest_first = highest_first
        self.size = 0
        self.priority = t.array("priority", [0] * capacity, layout="heap")
        self.item_at = [0] * capacity
        self.position = t.array("position", [-1] * item_limit)
        self.priority.range("heap", 0, -1)
        self.t.set("size", self.size)

    def push(self, item: int, priority: int) -> bool:
        """Add an item that is not in the queue. Refused when the queue is full."""
        if self.size == self.capacity:
            self.t.note("The queue is full: push refused")
            return False
        slot = self.size
        self.priority.set(slot, priority)
        self.item_at[slot] = item
        self.position.set(item, slot)
        self.size += 1
        self.priority.range("heap", 0, self.size - 1)
        self.t.set("size", self.size)
        self._sift_up(slot)
        return True

    def peek(self) -> tuple[int, int] | None:
        """The item that would be served next and its priority, or None if the queue is empty."""
        if self.size == 0:
            self.t.note("The queue is empty: nothing to peek at")
            return None
        item, priority = self.item_at[0], self.priority.get(0)
        self.t.set("first", f"item {item}, priority {priority}")
        return item, priority

    def pop(self) -> tuple[int, int] | None:
        """Remove and return the item that is served next and its priority, or None if the queue is empty."""
        if self.size == 0:
            self.t.note("The queue is empty: pop refused")
            return None
        item, priority = self.item_at[0], self.priority.get(0)
        self.t.set("popped", f"item {item}, priority {priority}")
        last = self.size - 1
        if last > 0:
            self._swap(0, last)  # the last leaf takes the root's place
        self.size -= 1
        self.priority.range("heap", 0, self.size - 1)
        self.priority.set(last, 0)
        self.position.set(item, -1)
        self.t.set("size", self.size)
        self._sift_down(0)
        return item, priority

    def change_priority(self, item: int, priority: int) -> bool:
        """Give a waiting item a new priority and move it to where it now belongs."""
        slot = self.position.get(item) if 0 <= item < self.position.size() else -1
        if slot == -1:
            self.t.note(f"Item {item} is not in the queue: nothing changes")
            return False
        old = self.priority.get(slot)
        self.priority.set(slot, priority)
        if (priority > old) == self.highest_first:
            self._sift_up(slot)  # it is now served sooner than before
        else:
            self._sift_down(slot)
        return True

    def _before(self, i: int, j: int) -> bool:
        """Is the priority in slot i served before the one in slot j?"""
        if self.highest_first:
            return self.priority.less(j, i)
        return self.priority.less(i, j)

    def _swap(self, i: int, j: int) -> None:
        """Exchange two slots: the priorities, the items beside them, and the items' recorded positions."""
        self.priority.swap(i, j)
        self.item_at[i], self.item_at[j] = self.item_at[j], self.item_at[i]
        self.position.set(self.item_at[i], i)
        self.position.set(self.item_at[j], j)

    def _sift_up(self, i: int) -> None:
        """Let slot i rise while it is served before its parent."""
        while i > 0:
            parent = (i - 1) // 2
            if not self._before(i, parent):
                break
            self._swap(i, parent)
            i = parent

    def _sift_down(self, i: int) -> None:
        """Let slot i sink until neither child is served before it."""
        while 2 * i + 1 < self.size:
            child = 2 * i + 1
            if child + 1 < self.size and self._before(child + 1, child):
                child += 1  # the child that is served first
            if not self._before(child, i):
                break
            self._swap(i, child)
            i = child

    def to_list(self) -> list[tuple[int, int]]:
        """The waiting (item, priority) pairs in heap order, untraced."""
        return list(zip(self.item_at[: self.size], self.priority.to_list()[: self.size]))


def merge_sorted(lists: list[list[int]], t: Tracer) -> list[int]:
    """Merge sorted lists into one: keep the head of every list in a queue and always take the smallest."""
    starts = []  # where each list begins in the row that shows them end to end
    row: list[int] = []
    for values in lists:
        starts.append(len(row))
        row.extend(values)
    source = t.array("lists", row)
    for k, values in enumerate(lists):
        if values:
            source.range(f"list {k}", starts[k], starts[k] + len(values) - 1)
    queue = PriorityQueue(t, len(lists), highest_first=False, item_limit=len(lists))
    merged = t.list("merged")
    taken = [0] * len(lists)  # how many values have been taken from each list
    for k, values in enumerate(lists):
        if values:
            head = source.get(starts[k])
            source.mark(starts[k], "active")
            queue.push(k, head)
    while queue.size > 0:
        k, value = queue.pop()
        at = starts[k] + taken[k]  # where the value just taken sits in the row
        source.mark(at, "path")
        merged.append(value)
        taken[k] += 1
        if taken[k] < len(lists[k]):
            head = source.get(at + 1)  # the next head of the same list
            source.mark(at + 1, "active")
            queue.push(k, head)
    return merged.to_list()


def run(input: dict, t: Tracer) -> None:
    if "lists" in input:
        merge_sorted(input["lists"], t)
        return
    operations = input["operations"]
    pushes = sum(1 for operation in operations if operation[0] == "push")
    queue = PriorityQueue(t, input["capacity"], input["first"] == "highest", item_limit=pushes)
    next_item = 0  # each push gets the next item number, like a ticket
    for operation in operations:
        name = operation[0]
        if name == "push":
            queue.push(next_item, operation[1])
            next_item += 1
        elif name == "pop":
            queue.pop()
        elif name == "peek":
            queue.peek()
        elif name == "change_priority":
            queue.change_priority(operation[1], operation[2])
