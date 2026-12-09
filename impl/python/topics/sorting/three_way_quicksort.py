"""Quicksort with three-way partitioning (first element as pivot)."""

from algoviz import TracedArray, Tracer


def three_way_quicksort(a: TracedArray, t: Tracer) -> None:
    sort(a, t, 0, a.size() - 1)
    a.range("subarray", 0, -1)


def sort(a: TracedArray, t: Tracer, lo: int, hi: int) -> None:
    t.enter("sort", lo=lo, hi=hi)
    a.range("subarray", lo, hi)
    if lo < hi:
        # The pivot is the value that starts at a[lo]. Throughout the loop:
        #   a[lo..lt-1] < pivot,  a[lt..i-1] == pivot,  a[i..gt] not examined yet,  a[gt+1..hi] > pivot.
        lt, i, gt = lo, lo + 1, hi
        a.range("pivot block", lt, i - 1)
        while i <= gt:
            if a.less(i, lt):  # smaller: swap it in front of the pivot block
                a.swap(lt, i)
                lt += 1
                i += 1
                a.range("pivot block", lt, i - 1)
            elif a.less(lt, i):  # larger: swap it to the far end
                a.swap(i, gt)
                gt -= 1
            else:  # equal: the pivot block grows
                i += 1
                a.range("pivot block", lt, i - 1)
        for k in range(lt, gt + 1):
            a.mark(k, "done")
        a.range("pivot block", 0, -1)
        sort(a, t, lo, lt - 1)
        sort(a, t, gt + 1, hi)
    elif lo == hi:
        a.mark(lo, "done")
    t.exit()


def run(input: dict, t: Tracer) -> None:
    three_way_quicksort(t.array("a", input["values"]), t)
