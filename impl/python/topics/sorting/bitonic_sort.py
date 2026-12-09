"""Bitonic sort: a sorting network. It compares the same pairs of positions in the same order whatever the values are."""

from algoviz import TracedArray, Tracer


def bitonic_sort(a: TracedArray, t: Tracer) -> None:
    """Sort a, whose length must be a power of two."""
    n = a.size()
    stages = 0  # log2(n)
    while 2 << stages <= n:
        stages += 1
    t.set("comparators", n * stages * (stages + 1) // 4)  # the size of the network: it depends on n alone
    size = 2
    for stage in range(1, stages + 1):
        if size < n:
            t.note(f"Stage {stage}: merge bitonic sequences of length {size}, into rising and falling order in turn")
        else:
            t.note(f"Stage {stage}: merge the bitonic sequence of length {size} into rising order")
        for lo in range(0, n, size):
            # Neighbouring blocks are sorted in opposite directions, so that together they rise and
            # then fall: a bitonic sequence for the next stage. The last stage has one block, rising.
            bitonic_merge(a, lo, size, lo // size % 2 == 0)
        size *= 2
    if n > 1:
        a.range("bitonic sequence", 0, -1)
    for i in range(n):
        a.mark(i, "done")


def bitonic_merge(a: TracedArray, lo: int, size: int, rising: bool) -> None:
    """Sort a[lo..lo+size-1], which rises and then falls (or falls and then rises), into the given order."""
    a.range("bitonic sequence", lo, lo + size - 1)
    half = size // 2
    while half >= 1:
        # Compare each value with the one `half` further on. Afterwards each stretch of `half` values is
        # bitonic again, and no value is on the wrong side of the boundary between two stretches.
        for start in range(lo, lo + size, 2 * half):
            for i in range(start, start + half):
                compare_exchange(a, i, i + half, rising)
        half //= 2


def compare_exchange(a: TracedArray, i: int, j: int, rising: bool) -> None:
    """One comparator, for i < j: put the smaller of a[i] and a[j] first if rising, the larger first if not."""
    if rising:
        if a.less(j, i):
            a.swap(i, j)
    else:
        if a.less(i, j):
            a.swap(i, j)


def run(input: dict, t: Tracer) -> None:
    bitonic_sort(t.array("a", input["values"]), t)
