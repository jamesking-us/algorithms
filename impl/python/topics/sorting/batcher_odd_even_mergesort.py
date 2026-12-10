"""Batcher's odd-even mergesort: a sorting network. Layer by layer it compares fixed pairs of positions,
whatever the values are, merging sorted runs of length 1, 2, 4, ... into runs twice as long."""

from algoviz import TracedArray, Tracer


def odd_even_mergesort(a: TracedArray, t: Tracer) -> None:
    """Sort a, whose length must be a power of two."""
    n = a.size()
    stages = 0  # log2(n)
    while 2 << stages <= n:
        stages += 1
    t.set("comparators", ((stages * stages - stages + 4) << stages) // 4 - 1)  # depends on n alone
    width = 1
    while width < n:
        # Merge neighbouring sorted runs of length `width` into sorted runs of length 2 * width.
        gap = width
        while gap >= 1:
            # One layer: every comparator joins positions `gap` apart, and no two share a position,
            # so a circuit could do them all at once.
            if gap == width:
                t.note(f"Merge runs of {width} into runs of {2 * width}: first compare each value with the one {gap} further on")
            else:
                t.note(f"Next layer: compare values {gap} apart; the first and last {gap} of each run of {2 * width} sit it out")
            block = -1
            start = gap % width
            while start < n - gap:
                for i in range(min(gap, n - start - gap)):
                    lo, hi = start + i, start + i + gap
                    if lo // (2 * width) == hi // (2 * width):  # both inside the same pair of runs
                        if block != lo // (2 * width):
                            block = lo // (2 * width)
                            a.range("merge", block * 2 * width, block * 2 * width + 2 * width - 1)
                        compare_exchange(a, lo, hi)
                start += 2 * gap
            gap //= 2
        width *= 2
    if n > 1:
        a.range("merge", 0, -1)
    for i in range(n):
        a.mark(i, "done")


def compare_exchange(a: TracedArray, i: int, j: int) -> None:
    """One comparator, for i < j: put the smaller of a[i] and a[j] first."""
    if a.less(j, i):
        a.swap(i, j)


def run(input: dict, t: Tracer) -> None:
    odd_even_mergesort(t.array("a", input["values"]), t)
