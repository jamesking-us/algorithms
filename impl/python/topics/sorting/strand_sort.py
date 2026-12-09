"""Strand sort: pull an increasing strand out of the input, merge it into the output, and repeat."""

from algoviz import TracedArray, Tracer


def strand_sort(a: TracedArray, t: Tracer) -> None:
    """Sort a. Values not yet pulled stay packed at the front of a; the sorted output grows at its back."""
    n = a.size()
    strand = t.array("strand", [0] * n)
    strand.extent(0, n)
    remaining = n  # a[0..remaining-1] is still unsorted
    sorted_from = n  # a[sorted_from..n-1] is sorted
    strands = 0
    t.note("Pull an increasing strand out of the unsorted front of a, then merge it into the sorted back")
    while remaining > 0:
        strands += 1
        t.set("strands", strands)
        length = pull_strand(a, strand, remaining)
        remaining -= length
        merge(a, strand, length, sorted_from)
        sorted_from -= length
    for i in range(n):
        a.mark(i, "done")
    a.range("sorted", 0, -1)


def pull_strand(a: TracedArray, strand: TracedArray, remaining: int) -> int:
    """Move an increasing strand out of a[0..remaining-1] into `strand`: the first value, then every
    value at least as large as the last one taken. The rest close up at the front. Returns its length."""
    a.pointer("read", 0)
    first = a.get(0)
    strand.set(0, first)
    length = 1
    last = first
    keep = 0  # values that stay are packed into a[0..keep-1]
    for i in range(1, remaining):
        a.pointer("read", i)
        value = a.get(i)
        if value >= last:
            strand.set(length, value)
            length += 1
            last = value
        else:
            if keep != i:
                a.set(keep, value)
            keep += 1
    a.pointer("read", -1)
    a.range("unsorted", 0, keep - 1)
    return length


def merge(a: TracedArray, strand: TracedArray, length: int, sorted_from: int) -> None:
    """Merge the strand with the sorted a[sorted_from..n-1] into a[sorted_from-length..n-1], front to back.
    The slots just before the sorted part are free: exactly `length` values left the unsorted part."""
    n = a.size()
    k = sorted_from - length  # next slot to fill
    i = sorted_from  # next sorted value
    j = 0  # next strand value
    a.range("sorted", k, n - 1)
    while j < length:  # once the strand is used up, the rest of the sorted part is already in place
        take = strand.get(j)
        if i < n:
            here = a.get(i)
            if here <= take:
                take = here
                i += 1
            else:
                j += 1
        else:
            j += 1
        a.set(k, take)
        k += 1
    strand.extent(0, strand.size())


def run(input: dict, t: Tracer) -> None:
    strand_sort(t.array("a", input["values"]), t)
