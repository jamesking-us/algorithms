"""LSD radix sort in base 10: a stable counting sort on each digit, least significant first."""

from algoviz import TracedArray, Tracer

BASE = 10


def radix_sort(a: TracedArray, t: Tracer, largest: int) -> None:
    """Sort a, whose values must all be integers in 0..largest."""
    count = t.array("count", [0] * BASE)
    output = t.array("output", [0] * a.size())
    place = 1  # 1 selects the ones digit, 10 the tens, 100 the hundreds, ...
    while place <= largest:
        t.set("place", place)
        sort_by_digit(a, count, output, place)
        place *= BASE
    for i in range(a.size()):
        a.mark(i, "done")


def sort_by_digit(a: TracedArray, count: TracedArray, output: TracedArray, place: int) -> None:
    """Reorder a by one decimal digit, keeping values with the same digit in their current order."""
    n = a.size()
    for i in range(n):  # count how many values have each digit
        d = a.get(i) // place % BASE
        count.set(d, count.get(d) + 1)
    start = 0
    for d in range(BASE):  # turn each count into the position where that digit's block starts
        occurrences = count.get(d)
        count.set(d, start)
        start += occurrences
    for i in range(n):  # place each value at the next free position of its digit's block
        v = a.get(i)
        d = v // place % BASE
        position = count.get(d)
        output.set(position, v)
        output.mark(position, "visited")
        count.set(d, position + 1)
    for i in range(n):  # copy back
        a.set(i, output.get(i))
        output.mark(i, "idle")
    for d in range(BASE):  # clear the counts for the next digit
        count.set(d, 0)


def run(input: dict, t: Tracer) -> None:
    values = input["values"]
    radix_sort(t.array("a", values), t, max(values, default=0))
