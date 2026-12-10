"""Binary insertion sort: find each value's place in the sorted prefix by binary search, then shift to make room."""

from algoviz import TracedArray, Tracer


def binary_insertion_sort(a: TracedArray, t: Tracer) -> None:
    n = a.size()
    probes = 0  # comparisons made by the binary searches
    shifts = 0  # values moved one place right
    linear = 0  # comparisons plain insertion sort would have made, for contrast
    for i in range(1, n):
        a.range("prefix", 0, i)  # a[0..i-1] is sorted; a[i] joins it
        a.pointer("key", i)
        # Binary search a[0..i-1] for the first value larger than a[i]: the new value goes just before it,
        # after any equal values, which keeps the sort stable.
        lo, hi = 0, i
        while lo < hi:
            a.range("search", lo, hi - 1)
            mid = lo + (hi - lo) // 2
            a.pointer("mid", mid)
            probes += 1
            t.set("probes", probes)
            if a.less(i, mid):
                hi = mid
            else:
                lo = mid + 1
        a.pointer("mid", -1)
        a.range("search", 0, -1)
        linear += i - lo + (1 if lo > 0 else 0)  # one per larger value passed, and one to stop
        t.set("comparisons by scanning", linear)
        # Shift a[lo..i-1] one place right and drop the held value into the gap.
        if lo < i:
            key = a.get(i)
            for j in range(i, lo, -1):
                moved = a.get(j - 1)
                a.set(j, moved)
                shifts += 1
            t.set("shifts", shifts)
            a.set(lo, key)
    a.pointer("key", -1)
    a.range("prefix", 0, -1)
    for i in range(n):
        a.mark(i, "done")


def run(input: dict, t: Tracer) -> None:
    binary_insertion_sort(t.array("a", input["values"]), t)
