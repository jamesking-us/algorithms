"""Insertion sort: grow a sorted prefix by sinking each new value into place."""

from algoviz import TracedArray, Tracer


def insertion_sort(a: TracedArray) -> None:
    n = a.size()
    for i in range(1, n):
        a.range("prefix", 0, i)  # a[0..i-1] is sorted; a[i] joins it
        j = i
        while j > 0 and a.less(j, j - 1):
            a.swap(j - 1, j)
            j -= 1
    a.range("prefix", 0, -1)
    for i in range(n):
        a.mark(i, "done")


def run(input: dict, t: Tracer) -> None:
    insertion_sort(t.array("a", input["values"]))
