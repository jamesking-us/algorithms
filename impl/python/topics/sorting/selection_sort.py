"""Selection sort: repeatedly move the smallest remaining value to the front."""

from algoviz import TracedArray, Tracer


def selection_sort(a: TracedArray) -> None:
    n = a.size()
    for i in range(n - 1):
        smallest = i
        a.pointer("smallest", smallest)
        for j in range(i + 1, n):
            if a.less(j, smallest):
                smallest = j
                a.pointer("smallest", smallest)
        a.swap(i, smallest)
        a.mark(i, "done")
    a.pointer("smallest", -1)
    if n > 0:
        a.mark(n - 1, "done")  # the one value left is the largest


def run(input: dict, t: Tracer) -> None:
    selection_sort(t.array("a", input["values"]))
