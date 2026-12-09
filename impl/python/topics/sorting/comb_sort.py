"""Comb sort: bubble sort over values a gap apart, the gap shrinking by a factor of 1.3 until it is 1."""

from algoviz import TracedArray, Tracer


def comb_sort(a: TracedArray, t: Tracer) -> None:
    n = a.size()
    gap = n
    done = False
    while not done:
        gap = gap * 10 // 13  # divide by 1.3, in integers so that every language agrees
        if gap <= 1:
            gap = 1
            done = True  # with gap 1 this is bubble sort: a pass without a swap ends it
        t.set("gap", gap)
        for i in range(n - gap):
            if a.less(i + gap, i):
                a.swap(i, i + gap)
                done = False
    for i in range(n):
        a.mark(i, "done")


def run(input: dict, t: Tracer) -> None:
    comb_sort(t.array("a", input["values"]), t)
