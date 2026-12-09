"""Counting inversions: merge sort that also counts the pairs it finds out of order."""

from algoviz import TracedArray, Tracer


class InversionCounter:
    """Sorts an array by merge sort, adding up the inversions each merge uncovers."""

    def __init__(self, a: TracedArray, t: Tracer) -> None:
        self.a = a
        self.aux = t.array("aux", a.to_list())  # scratch space: each merge overwrites the part it uses
        self.t = t
        self.total = 0  # inversions found so far

    def sort(self, lo: int, hi: int) -> None:
        """Sort a[lo..hi], counting the inversions inside it."""
        self.t.enter("sort", lo=lo, hi=hi)
        if lo < hi:
            mid = (lo + hi) // 2
            self.sort(lo, mid)
            self.sort(mid + 1, hi)
            self.merge(lo, mid, hi)
        self.t.exit()

    def merge(self, lo: int, mid: int, hi: int) -> None:
        """Merge the sorted runs a[lo..mid] and a[mid+1..hi], counting the pairs split between them that are out of order."""
        a, aux, t = self.a, self.aux, self.t
        a.range("subarray", lo, hi)
        aux.range("left run", lo, mid)
        aux.range("right run", mid + 1, hi)
        for k in range(lo, hi + 1):
            aux.set(k, a.get(k))
        i, j = lo, mid + 1
        before = self.total
        for k in range(lo, hi + 1):
            if i > mid or (j <= hi and aux.less(j, i)):
                if i <= mid:
                    # The right value is smaller than every value still waiting in the left run.
                    # It stood behind each of them, so each one makes an inversion with it.
                    aux.range("greater and before it", i, mid)
                    self.total += mid - i + 1
                    t.set("inversions", self.total)
                a.set(k, aux.get(j))
                j += 1
            else:
                a.set(k, aux.get(i))
                i += 1
        if self.total > before:
            aux.range("greater and before it", 0, -1)


def count_inversions(a: TracedArray, t: Tracer) -> int:
    """Sort a and return the number of pairs i < j with a[i] > a[j] it had before."""
    counter = InversionCounter(a, t)
    t.set("inversions", 0)
    counter.sort(0, a.size() - 1)
    a.range("subarray", 0, -1)
    counter.aux.range("left run", 0, -1)
    counter.aux.range("right run", 0, -1)
    return counter.total


def run(input: dict, t: Tracer) -> None:
    count_inversions(t.array("values", input["values"]), t)
