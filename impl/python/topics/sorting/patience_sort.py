"""Patience sort: deal the values onto piles as in the card game, then merge the piles by their tops."""

from algoviz import TracedArray, TracedBuckets, Tracer


def patience_sort(a: TracedArray, t: Tracer) -> None:
    n = a.size()
    piles = t.buckets("piles", n)  # never more piles than values; the top of a pile is its last entry
    count = deal(a, piles, t)
    merge(a, piles, count, t)


def deal(a: TracedArray, piles: TracedBuckets, t: Tracer) -> int:
    """Put each value on the leftmost pile whose top is at least as large. Returns the number of piles."""
    n = a.size()
    count = 0
    top_from = [-1] * n  # for each pile, the position in a of the value now on top
    before = [-1] * n  # for each position, the top of the pile to the left when its value was dealt
    t.note("Deal: each value goes on the leftmost pile whose top is at least as large, or starts a new pile")
    for i in range(n):
        a.pointer("next", i)
        value = a.get(i)
        # Every pile's top is smaller than the top of the pile to its right, so binary search finds the pile.
        lo, hi = 0, count
        while lo < hi:
            mid = (lo + hi) // 2
            top = piles.key(mid, piles.size(mid) - 1)
            if top < value:
                lo = mid + 1
            else:
                hi = mid
        piles.put(lo, value)
        a.mark(i, "visited")
        before[i] = top_from[lo - 1] if lo > 0 else -1
        top_from[lo] = i
        if lo == count:
            count += 1
            t.set("pile count", count)
    a.pointer("next", -1)
    if count > 0:
        # Following "the top to the left" back from the last pile spells out an increasing subsequence.
        t.note(f"Piles: {count}, the length of the longest increasing subsequence; one is marked")
        i = top_from[count - 1]
        while i >= 0:
            a.mark(i, "path")
            i = before[i]
    return count


def merge(a: TracedArray, piles: TracedBuckets, count: int, t: Tracer) -> None:
    """Write the values back smallest first. Every pile is sorted with its smallest value on top."""
    if count == 0:
        return
    t.note("Merge: the smallest value left is on top of some pile; a priority queue of the tops finds it")
    tops = t.priority_queue("pile tops")  # entries are piles, ordered by their tops
    for p in range(count):
        top = piles.key(p, piles.size(p) - 1)
        tops.push(p, top)
    for k in range(a.size()):
        p = tops.pop()
        size = piles.size(p)
        value = piles.peek_key(p, size - 1)
        piles.remove(p, size - 1)
        a.set(k, value)
        a.mark(k, "done")
        if size > 1:
            top = piles.key(p, size - 2)
            tops.push(p, top)


def run(input: dict, t: Tracer) -> None:
    patience_sort(t.array("a", input["values"]), t)
