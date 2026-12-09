"""Longest bitonic subsequence: the longest run that rises and then falls, from two passes of LIS."""

from algoviz import TracedArray, Tracer


def longest_bitonic_subsequence(a: TracedArray, t: Tracer) -> list[int]:
    """Return the indices of a longest subsequence of a that strictly increases and then strictly decreases."""
    n = a.size()
    rising = t.array("rising", [0] * n)  # rising[i]: the longest increasing run that ends at a[i]
    falling = t.array("falling", [0] * n)  # falling[i]: the longest decreasing run that starts at a[i]
    before = [-1] * n  # the element before a[i] in its rising run, or -1
    after = [-1] * n  # the element after a[i] in its falling run, or -1

    # From the left: the longest increasing subsequence ending at each element.
    for i in range(n):
        a.pointer("i", i)
        best = 1
        for j in range(i):
            if a.less(j, i):
                candidate = rising.get(j) + 1
                if candidate > best:
                    best = candidate
                    before[i] = j
        rising.set(i, best)

    # From the right: the longest decreasing subsequence starting at each element.
    for i in range(n - 1, -1, -1):
        a.pointer("i", i)
        best = 1
        for j in range(i + 1, n):
            if a.less(j, i):
                candidate = falling.get(j) + 1
                if candidate > best:
                    best = candidate
                    after[i] = j
        falling.set(i, best)
    a.pointer("i", -1)

    # Join them at every possible peak; the peak is counted in both, so subtract one.
    total = t.array("bitonic", [0] * n)
    peak = 0
    for i in range(n):
        up = rising.get(i)
        down = falling.get(i)
        total.set(i, up + down - 1)
        if total.peek(i) > total.peek(peak):
            peak = i
    total.mark(peak, "done")
    a.mark(peak, "pivot")
    t.set("longest", total.peek(peak))

    # Walk back down the rising side and forward down the falling side.
    indices = []
    k = before[peak]
    while k != -1:
        a.mark(k, "path")
        indices.append(k)
        k = before[k]
    indices.reverse()
    indices.append(peak)
    k = after[peak]
    while k != -1:
        a.mark(k, "path")
        indices.append(k)
        k = after[k]
    return indices


def run(input: dict, t: Tracer) -> None:
    longest_bitonic_subsequence(t.array("a", input["values"]), t)
