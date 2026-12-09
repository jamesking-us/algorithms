"""Introsort: quicksort that counts how deep it has gone and hands a range to heapsort when that is too deep."""

from algoviz import TracedArray, Tracer

SMALL = 5  # a range shorter than this is finished by insertion sort; libraries use 16 to 32


def introsort(a: TracedArray, t: Tracer) -> None:
    n = a.size()
    limit = 2 * floor_log2(n)  # balanced quicksort needs about log2(n) levels; twice that means it is going badly
    t.set("depth limit", limit)
    sort(a, t, 0, n - 1, 0, limit)
    a.range("subarray", 0, -1)


def sort(a: TracedArray, t: Tracer, lo: int, hi: int, depth: int, limit: int) -> None:
    t.enter("sort", lo=lo, hi=hi, depth=depth)
    a.range("subarray", lo, hi)
    if hi - lo + 1 < SMALL:
        insertion_sort(a, lo, hi)
    elif depth == limit:
        t.note(f"Depth {depth} is the limit: quicksort stops here and heapsort finishes positions {lo} to {hi}")
        heapsort(a, lo, hi)
    else:
        p = partition(a, lo, hi)
        sort(a, t, lo, p - 1, depth + 1, limit)
        sort(a, t, p + 1, hi, depth + 1, limit)
    t.exit()


def partition(a: TracedArray, lo: int, hi: int) -> int:
    """Partition a[lo..hi] around the median of its first, middle and last values; return the pivot's index."""
    mid = (lo + hi) // 2
    # Put the three samples in order. Then a[lo] and a[hi] are already on the correct sides of the pivot, a[mid].
    if a.less(mid, lo):
        a.swap(lo, mid)
    if a.less(hi, lo):
        a.swap(lo, hi)
    if a.less(hi, mid):
        a.swap(mid, hi)
    a.swap(mid, hi - 1)  # park the pivot beside the last value while the rest is partitioned
    a.mark(hi - 1, "pivot")
    i = lo + 1
    for j in range(lo + 1, hi - 1):
        if a.less(j, hi - 1):
            a.swap(i, j)
            i += 1
    a.mark(hi - 1, "idle")
    a.swap(i, hi - 1)
    a.mark(i, "done")
    return i


def insertion_sort(a: TracedArray, lo: int, hi: int) -> None:
    """Sort a[lo..hi]: let each value in turn sink leftwards past the larger ones before it."""
    for i in range(lo + 1, hi + 1):
        j = i
        while j > lo and a.less(j, j - 1):
            a.swap(j - 1, j)
            j -= 1
    for i in range(lo, hi + 1):
        a.mark(i, "done")


def heapsort(a: TracedArray, lo: int, hi: int) -> None:
    """Sort a[lo..hi] in O(n log n) whatever its order: build a max-heap there, then move its largest to the end."""
    n = hi - lo + 1
    a.range("heap", lo, hi)
    for i in range(n // 2 - 1, -1, -1):
        sift_down(a, lo, i, n)
    for end in range(n - 1, 0, -1):
        a.swap(lo, lo + end)
        a.mark(lo + end, "done")
        a.range("heap", lo, lo + end - 1)
        sift_down(a, lo, 0, end)
    a.range("heap", 0, -1)
    a.mark(lo, "done")


def sift_down(a: TracedArray, lo: int, i: int, n: int) -> None:
    """Let the heap's value i sink until neither child is larger. The heap is a[lo..lo+n-1], with its root at lo."""
    while 2 * i + 1 < n:
        child = 2 * i + 1
        if child + 1 < n and a.less(lo + child, lo + child + 1):
            child += 1  # the larger of the two children
        if not a.less(lo + i, lo + child):
            break
        a.swap(lo + i, lo + child)
        i = child


def floor_log2(n: int) -> int:
    """The largest k with 2^k <= n, and 0 when n is 0."""
    k = 0
    while n > 1:
        n //= 2
        k += 1
    return k


def run(input: dict, t: Tracer) -> None:
    introsort(t.array("a", input["values"]), t)
