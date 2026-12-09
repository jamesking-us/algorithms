"""Bucket sort: scatter the values into buckets that each cover part of the range, then sort each bucket."""

from algoviz import TracedArray, Tracer


def bucket_sort(a: TracedArray, t: Tracer, count: int, limit: int) -> None:
    """Sort a, whose values must all be integers in 0..limit-1, using `count` buckets of equal width."""
    n = a.size()
    buckets = t.buckets("buckets", count)

    t.note("Scatter: each value goes into the bucket that covers its part of the range")
    for i in range(n):
        v = a.get(i)
        b = v * count // limit
        t.set("bucket", f"floor({v} * {count} / {limit}) = {b}")
        buckets.put(b, v)

    t.note("Gather: empty the buckets in order into the array, and sort each one's stretch by insertion")
    start = 0  # where the current bucket's values begin in the array
    for b in range(count):
        size = buckets.size(b)
        if size == 0:
            continue
        end = start + size - 1
        a.range("bucket", start, end)
        for i in range(start, end + 1):
            v = buckets.peek_key(b, 0)
            buckets.remove(b, 0)
            a.set(i, v)
        insertion_sort(a, start, end)
        for i in range(start, end + 1):
            a.mark(i, "done")
        start = end + 1
    if n > 0:
        a.range("bucket", 0, -1)


def insertion_sort(a: TracedArray, lo: int, hi: int) -> None:
    """Sort a[lo..hi]: let each value in turn sink leftwards past the larger ones before it."""
    for i in range(lo + 1, hi + 1):
        j = i
        while j > lo and a.less(j, j - 1):
            a.swap(j, j - 1)
            j -= 1


def run(input: dict, t: Tracer) -> None:
    bucket_sort(t.array("a", input["values"]), t, input["buckets"], input["limit"])
