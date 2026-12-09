"""Pancake sort: sort using only prefix reversals ("flips"), bringing the largest value to the top and then to the bottom."""

from algoviz import TracedArray, Tracer


def pancake_sort(a: TracedArray, t: Tracer) -> None:
    flips = 0
    t.set("flips", flips)
    for size in range(a.size(), 1, -1):  # a[size..] is sorted and final
        a.range("stack", 0, size - 1)
        largest = 0
        a.pointer("largest", largest)
        for i in range(1, size):
            if a.less(largest, i):
                largest = i
                a.pointer("largest", largest)
        a.pointer("largest", -1)
        if largest != size - 1:
            if largest != 0:
                flip(a, largest)  # the largest value to the front...
                flips += 1
                t.set("flips", flips)
            flip(a, size - 1)  # ...and from there to the end of the stack
            flips += 1
            t.set("flips", flips)
        a.mark(size - 1, "done")
    a.range("stack", 0, -1)
    if a.size() > 0:
        a.mark(0, "done")


def flip(a: TracedArray, k: int) -> None:
    """Reverse a[0..k], the only move allowed: a spatula under pancake k turns over everything above it."""
    a.range("flip", 0, k)
    i, j = 0, k
    while i < j:
        a.swap(i, j)
        i += 1
        j -= 1
    a.range("flip", 0, -1)


def run(input: dict, t: Tracer) -> None:
    pancake_sort(t.array("a", input["values"]), t)
