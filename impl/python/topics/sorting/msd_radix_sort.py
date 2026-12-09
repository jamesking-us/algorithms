"""MSD radix sort in base 10: split the values by leading digit, then sort each group by the next digit."""

from algoviz import TracedArray, Tracer

BASE = 10


def msd_radix_sort(a: TracedArray, t: Tracer, largest: int) -> None:
    """Sort a, whose values are integers in 0..largest. Shorter values have leading zeros."""
    count = t.array("count", [0] * BASE)
    aux = t.array("aux", [0] * a.size())
    place = 1  # the place value of the leading digit of the largest value
    while place <= largest // BASE:
        place *= BASE
    sort(a, count, aux, t, 0, a.size() - 1, place)
    a.range("group", 0, -1)


def sort(
    a: TracedArray, count: TracedArray, aux: TracedArray, t: Tracer, lo: int, hi: int, place: int
) -> None:
    """Sort a[lo..hi], whose values agree on every digit above `place`."""
    if lo > hi:
        return
    a.range("group", lo, hi)
    if lo == hi or place == 0:  # one value, or no digits left to tell them apart
        for i in range(lo, hi + 1):
            a.mark(i, "done")
        return
    t.enter("sort", lo=lo, hi=hi, place=place)
    for i in range(lo, hi + 1):  # count how many values have each digit
        d = a.get(i) // place % BASE
        seen = count.get(d)
        count.set(d, seen + 1)
    start = [0] * (BASE + 1)  # where each digit's block starts, counted from lo; start[BASE] is the end
    for d in range(BASE):  # turn each count into the position where that digit's block starts
        occurrences = count.get(d)
        if occurrences > 0:
            count.set(d, start[d])
        start[d + 1] = start[d] + occurrences
    for i in range(lo, hi + 1):  # place each value at the next free position of its digit's block
        v = a.get(i)
        d = v // place % BASE
        position = count.get(d)
        aux.set(lo + position, v)
        count.set(d, position + 1)
    for i in range(lo, hi + 1):  # copy back
        v = aux.get(i)
        a.set(i, v)
    for d in range(BASE):  # clear the counts for the next call
        if start[d + 1] > start[d]:
            count.set(d, 0)
    for d in range(BASE):  # each block agrees on one more digit: sort it by the next one
        sort(a, count, aux, t, lo + start[d], lo + start[d + 1] - 1, place // BASE)
    t.exit()


def run(input: dict, t: Tracer) -> None:
    values = input["values"]
    msd_radix_sort(t.array("a", values), t, max(values, default=0))
