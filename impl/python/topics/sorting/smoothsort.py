"""Smoothsort: heapsort over a row of Leonardo heaps; an input already in order takes only O(n)."""

from algoviz import TracedArray, Tracer

# Leonardo numbers: L(0) = L(1) = 1, L(k) = L(k-1) + L(k-2) + 1. A heap of order k holds L(k) values.
LEONARDO = [1, 1]
while LEONARDO[-1] < 1 << 30:
    LEONARDO.append(LEONARDO[-1] + LEONARDO[-2] + 1)


def smoothsort(a: TracedArray, t: Tracer) -> None:
    n = a.size()
    # The array is a row of heaps, left to right, of strictly decreasing orders (except that the
    # last two may be orders 1 and 0). A heap of order k >= 2 is its root, at its right end, over a
    # heap of order k-1 (on the left) and a heap of order k-2 (just before the root).
    orders: list[int] = []
    shown = Ranges()
    t.note("Grow: add each value as a new heap, or as the root over the last two heaps")
    for end in range(n):
        if len(orders) >= 2 and orders[-2] == orders[-1] + 1:
            k = orders.pop()
            orders[-1] = k + 2  # the two last heaps and the new value make one heap
        elif orders and orders[-1] == 1:
            orders.append(0)
        else:
            orders.append(1)
        shown.update(a, orders, end)
        rectify(a, orders, len(orders) - 1, end)
    t.note("Shrink: the largest root is at the end; take it off and expose its two subheaps")
    for end in range(n - 1, -1, -1):
        k = orders.pop()
        a.mark(end, "done")
        if k >= 2:
            orders.append(k - 1)
            orders.append(k - 2)
            shown.update(a, orders, end - 1)
            rectify(a, orders, len(orders) - 2, end - 1 - LEONARDO[k - 2])
            rectify(a, orders, len(orders) - 1, end - 1)
        else:
            shown.update(a, orders, end - 1)


def rectify(a: TracedArray, orders: list[int], h: int, root: int) -> None:
    """Heap h (root at `root`) has a new root. Move it left along the roots until the roots
    increase from left to right, then let it sink into the heap where it stops."""
    while h > 0:
        previous = root - LEONARDO[orders[h]]  # the root of the heap to the left
        k = orders[h]
        largest = root  # the largest of this root and its two children
        if k >= 2:
            right = root - 1
            left = right - LEONARDO[k - 2]
            if a.less(largest, left):
                largest = left
            if a.less(largest, right):
                largest = right
        if not a.less(largest, previous):
            break
        a.swap(previous, root)
        root = previous
        h -= 1
    sift_down(a, root, orders[h])


def sift_down(a: TracedArray, root: int, k: int) -> None:
    """Let a[root] sink into its heap of order k until neither child is larger."""
    while k >= 2:
        right = root - 1
        left = right - LEONARDO[k - 2]
        child, child_order = left, k - 1
        if a.less(left, right):
            child, child_order = right, k - 2
        if not a.less(root, child):
            break
        a.swap(root, child)
        root, k = child, child_order


class Ranges:
    """The brackets under the array, one per heap, named by the heap's order: L3 holds 5 values."""

    def __init__(self) -> None:
        self.lo = [-1] * len(LEONARDO)
        self.hi = [-1] * len(LEONARDO)

    def update(self, a: TracedArray, orders: list[int], end: int) -> None:
        """Show the heaps `orders` laid out so that the last one ends at `end`. Only changes are recorded."""
        lo = [-1] * len(LEONARDO)
        hi = [-1] * len(LEONARDO)
        start = end + 1
        for k in reversed(orders):
            hi[k] = start - 1
            start -= LEONARDO[k]
            lo[k] = start
        for k in range(len(LEONARDO)):  # first remove the brackets of heaps that are gone
            if self.hi[k] >= 0 and hi[k] < 0:
                a.range(f"L{k}", 0, -1)
        for k in orders:  # then draw new or moved ones, left to right
            if lo[k] != self.lo[k] or hi[k] != self.hi[k]:
                a.range(f"L{k}", lo[k], hi[k])
        self.lo, self.hi = lo, hi


def run(input: dict, t: Tracer) -> None:
    smoothsort(t.array("a", input["values"]), t)
