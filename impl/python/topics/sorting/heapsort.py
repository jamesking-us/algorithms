"""Heapsort: build a max-heap in the array, then repeatedly move its largest value to the end."""

from algoviz import TracedArray, Tracer


def heapsort(a: TracedArray, t: Tracer) -> None:
    n = a.size()
    t.note("Build a max-heap: sift down every parent, from the last one back to the root")
    a.range("heap", 0, n - 1)
    for i in range(n // 2 - 1, -1, -1):
        sift_down(a, i, n)
    t.note("Repeat: swap the largest value to the end of the heap, shrink the heap, repair it")
    for end in range(n - 1, 0, -1):
        a.swap(0, end)
        a.mark(end, "done")
        a.range("heap", 0, end - 1)
        sift_down(a, 0, end)
    a.range("heap", 0, -1)
    if n > 0:
        a.mark(0, "done")


def sift_down(a: TracedArray, i: int, n: int) -> None:
    """Let a[i] sink until neither child is larger. The heap is a[0..n-1]; i's children are 2i+1 and 2i+2."""
    while 2 * i + 1 < n:
        child = 2 * i + 1
        if child + 1 < n and a.less(child, child + 1):
            child += 1  # the larger of the two children
        if not a.less(i, child):
            break
        a.swap(i, child)
        i = child


def run(input: dict, t: Tracer) -> None:
    heapsort(t.array("a", input["values"], layout="heap"), t)
