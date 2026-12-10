"""Partition problem: split the numbers into two groups with equal sums, by subset sum to half the total."""

from algoviz import TracedArray, TracedList, Tracer


def partition(values: TracedArray, first: TracedList, second: TracedList, t: Tracer) -> bool:
    """Put every value in `first` or `second` so that both add up to the same. Return False if that cannot be done."""
    n = values.size()
    total = 0
    for i in range(n):
        total += values.get(i)
    t.set("total", total)
    if total % 2 == 1:
        t.note(f"The total {total} is odd: no two groups of whole numbers can have equal sums")
        return False
    half = total // 2
    t.set("half", half)

    # reach[i][s] is 1 if some of the first i values add up to exactly s.
    reach = t.table("reach", ["none"] + [str(values.peek(i)) for i in range(n)], [str(s) for s in range(half + 1)])
    reach.set(0, 0, 1)  # no values add up to 0
    for s in range(1, half + 1):
        reach.set(0, s, 0)
    for i in range(1, n + 1):
        value = values.peek(i - 1)
        values.pointer("i", i - 1)
        for s in range(half + 1):
            reachable = reach.get(i - 1, s)  # leave the value out
            if reachable == 0 and value <= s:
                reachable = reach.get(i - 1, s - value)  # put the value in
            reach.set(i, s, reachable)
    values.pointer("i", -1)

    if reach.value(n, half) == 0:
        t.note(f"No group of the values adds up to {half}")
        return False

    # Walk back from the corner. Where the cell above also holds 1, the value was not needed.
    s = half
    for i in range(n, 0, -1):
        if reach.value(i - 1, s) == 1:
            reach.mark(i, s, "visited")
            values.mark(i - 1, "visited")
            second.append(values.peek(i - 1))
        else:
            reach.mark(i, s, "path")
            values.mark(i - 1, "path")
            first.append(values.peek(i - 1))
            s -= values.peek(i - 1)
    return True


def run(input: dict, t: Tracer) -> None:
    values = t.array("values", input["values"])
    first = t.list("first group")
    second = t.list("second group")
    partition(values, first, second, t)
