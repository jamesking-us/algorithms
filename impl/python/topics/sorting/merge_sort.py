"""Top-down merge sort with one auxiliary array."""

from algoviz import TracedArray, Tracer


def merge_sort(a: TracedArray, t: Tracer) -> None:
    aux = t.array("aux", a.to_list())  # scratch space: each merge overwrites the part it uses
    sort(a, aux, t, 0, a.size() - 1)
    a.range("subarray", 0, -1)
    aux.range("left run", 0, -1)
    aux.range("right run", 0, -1)
    if a.size() == 1:
        a.mark(0, "done")


def sort(a: TracedArray, aux: TracedArray, t: Tracer, lo: int, hi: int) -> None:
    t.enter("sort", lo=lo, hi=hi)
    if lo < hi:
        mid = (lo + hi) // 2
        sort(a, aux, t, lo, mid)
        sort(a, aux, t, mid + 1, hi)
        merge(a, aux, lo, mid, hi)
    t.exit()


def merge(a: TracedArray, aux: TracedArray, lo: int, mid: int, hi: int) -> None:
    """Merge the sorted runs a[lo..mid] and a[mid+1..hi] into one sorted run."""
    last = lo == 0 and hi == a.size() - 1  # the last merge puts every value in its final position
    a.range("subarray", lo, hi)
    aux.range("left run", lo, mid)
    aux.range("right run", mid + 1, hi)
    for k in range(lo, hi + 1):
        aux.set(k, a.get(k))
    i, j = lo, mid + 1
    for k in range(lo, hi + 1):
        # Take from the right run only if its value is strictly smaller, so equal values keep their order.
        if i > mid or (j <= hi and aux.less(j, i)):
            a.set(k, aux.get(j))
            j += 1
        else:
            a.set(k, aux.get(i))
            i += 1
        if last:
            a.mark(k, "done")


def run(input: dict, t: Tracer) -> None:
    merge_sort(t.array("a", input["values"]), t)
