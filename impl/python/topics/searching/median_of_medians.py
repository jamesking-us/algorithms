"""Median of medians: selection in linear time in the worst case, by choosing a pivot that cannot be bad."""

from algoviz import TracedArray, Tracer


def median_of_medians(a: TracedArray, t: Tracer, k: int) -> int:
    """Return the k-th smallest value, counting from k = 0 for the minimum.

    Rearranges a so that the answer is at index k. Requires 0 <= k < a.size().
    """
    t.set("k", k)
    a.pointer("k", k)
    select(a, t, 0, a.size() - 1, k)
    a.range("search", k, k)
    answer = a.get(k)
    a.mark(k, "path")
    return answer


def select(a: TracedArray, t: Tracer, lo: int, hi: int, k: int) -> None:
    """Rearrange a[lo..hi] so that a[k] holds the value that sorting the range would put there."""
    t.enter("select", lo=lo, hi=hi, k=k)
    a.range("search", lo, hi)
    if hi - lo < 5:
        insertion_sort(a, lo, hi)
    else:
        pivot = median_of_group_medians(a, t, lo, hi)
        a.range("search", lo, hi)
        lt, gt = partition(a, lo, hi, pivot)
        t.note(f"Pivot {a.peek(lt)}: {lt - lo} of the {hi - lo + 1} values are smaller and {hi - gt} are larger")
        if k < lt:
            select(a, t, lo, lt - 1, k)
        elif k > gt:
            select(a, t, gt + 1, hi, k)
    t.exit()


def median_of_group_medians(a: TracedArray, t: Tracer, lo: int, hi: int) -> int:
    """Find a pivot for a[lo..hi] that is certain to be near the middle; return its index."""
    # Sort each group of five (the last may be shorter): its median is then its middle value.
    for start in range(lo, hi + 1, 5):
        end = min(start + 4, hi)
        a.range("group", start, end)
        insertion_sort(a, start, end)
        a.mark((start + end) // 2, "active")
    a.range("group", 0, -1)
    # Gather the medians at the front of the range.
    count = 0
    for start in range(lo, hi + 1, 5):
        median = (start + min(start + 4, hi)) // 2
        a.mark(median, "idle")
        a.swap(lo + count, median)
        count += 1
    a.range("row of medians", lo, lo + count - 1)
    # Their median is found by this same algorithm, on a fifth as many values.
    middle = lo + (count - 1) // 2
    select(a, t, lo, lo + count - 1, middle)
    if count > 5:  # that call partitioned: its marks are true of the medians, not of this range
        for i in range(lo, lo + count):
            a.mark(i, "idle")
    a.range("row of medians", 0, -1)
    return middle


def partition(a: TracedArray, lo: int, hi: int, pivot: int) -> tuple[int, int]:
    """Split a[lo..hi] three ways around the value at index pivot.

    Returns (lt, gt): a[lo..lt-1] is smaller than the pivot, a[lt..gt] equals it, a[gt+1..hi] is larger.
    """
    a.swap(pivot, hi)  # park the pivot at the end while the others are split
    a.mark(hi, "pivot")
    # Throughout the loop:
    #   a[lo..lt-1] < pivot,  a[lt..i-1] == pivot,  a[i..gt] not examined yet,  a[gt+1..hi-1] > pivot.
    lt, i, gt = lo, lo, hi - 1
    while i <= gt:
        if a.less(i, hi):
            a.swap(lt, i)
            lt += 1
            i += 1
        elif a.less(hi, i):
            a.swap(i, gt)
            gt -= 1
        else:
            i += 1
    gt += 1
    a.swap(gt, hi)  # the pivot joins the values equal to it
    a.mark(hi, "idle")
    for j in range(lt, gt + 1):
        a.mark(j, "done")
    return lt, gt


def insertion_sort(a: TracedArray, lo: int, hi: int) -> None:
    """Sort a[lo..hi], at most five values."""
    for i in range(lo + 1, hi + 1):
        j = i
        while j > lo and a.less(j, j - 1):
            a.swap(j - 1, j)
            j -= 1


def run(input: dict, t: Tracer) -> None:
    median_of_medians(t.array("a", input["values"]), t, input["k"])
