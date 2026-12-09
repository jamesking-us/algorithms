"""Longest increasing subsequence, the quadratic way: extend the best run that ends earlier."""

from algoviz import TracedArray, Tracer


def longest_increasing_subsequence(a: TracedArray, t: Tracer) -> list[int]:
    """Return the indices of a longest strictly increasing subsequence of a."""
    n = a.size()
    length = t.array("length", [0] * n)  # length[i]: the longest increasing run that ends at a[i]
    previous = [-1] * n  # the element before a[i] in that run, or -1 if a[i] starts it
    longest = 0
    last = -1

    for i in range(n):
        a.pointer("i", i)
        best = 1  # a[i] on its own
        for j in range(i):
            if a.less(j, i):
                candidate = length.get(j) + 1  # put a[i] after the best run ending at a[j]
                if candidate > best:
                    best = candidate
                    previous[i] = j
        length.set(i, best)
        if best > longest:
            longest = best
            last = i
    t.set("longest", longest)

    # Walk back through the links from the end of the longest run.
    indices = []
    k = last
    while k != -1:
        a.mark(k, "path")
        indices.append(k)
        k = previous[k]
    indices.reverse()
    return indices


def run(input: dict, t: Tracer) -> None:
    longest_increasing_subsequence(t.array("a", input["values"]), t)
