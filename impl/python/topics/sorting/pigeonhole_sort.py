"""Pigeonhole sort: one hole for every value in the range, each value dropped into its own hole, then the holes emptied in order."""

from algoviz import TracedArray, Tracer


def pigeonhole_sort(a: TracedArray, t: Tracer) -> None:
    n = a.size()
    if n == 0:
        return
    t.note("Find the smallest and largest values: the range decides how many holes there are")
    smallest = largest = a.get(0)
    for i in range(1, n):
        v = a.get(i)
        smallest = min(smallest, v)
        largest = max(largest, v)
    t.set("min", smallest)
    t.set("max", largest)
    # Hole h is for the value smallest + h, and is headed by that value.
    holes = t.buckets("holes", largest - smallest + 1, [str(smallest + h) for h in range(largest - smallest + 1)])

    t.note("Drop each value into its hole")
    for i in range(n):
        v = a.get(i)
        h = v - smallest
        t.set("hole", h)
        holes.put(h, v)
    t.set("hole", None)

    t.note("Visit the holes in order and take the values out, first in first out")
    k = 0
    for h in range(holes.count()):
        holes.probe(h)
        while holes.size(h) > 0:
            v = holes.peek_key(h, 0)
            holes.remove(h, 0)
            a.set(k, v)
            a.mark(k, "done")
            k += 1


def run(input: dict, t: Tracer) -> None:
    pigeonhole_sort(t.array("a", input["values"]), t)
