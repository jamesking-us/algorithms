"""Search in a rotated sorted array: binary search, deciding at each step which half is still in sorted order."""

from algoviz import TracedArray, Tracer


def rotated_search(a: TracedArray, t: Tracer, target: int) -> int:
    """Return the index of target in a, or -1 if it is absent.

    a is a rising array of distinct values that has been rotated: some prefix was moved to the end."""
    t.set("target", target)
    lo, hi = 0, a.size() - 1
    a.range("search", lo, hi)
    while lo <= hi:
        old_lo, old_hi = lo, hi
        mid = lo + (hi - lo) // 2
        a.pointer("mid", mid)
        value = a.get(mid)
        if value == target:
            a.mark(mid, "path")
            a.range("sorted half", 0, -1)
            return mid
        first = a.get(lo)
        if first <= value:
            # a[lo..mid] rises: the break, if any, is to the right of mid.
            a.range("sorted half", lo, mid)
            if first <= target < value:
                t.note(f"a[{lo}..{mid}] is sorted and {first} <= {target} < {value}: keep the left half")
                hi = mid - 1
            else:
                t.note(f"a[{lo}..{mid}] is sorted but {target} is not between {first} and {value}: keep the right half")
                lo = mid + 1
        else:
            # The break is in a[lo..mid], so a[mid..hi] rises.
            last = a.get(hi)
            a.range("sorted half", mid, hi)
            if value < target <= last:
                t.note(f"a[{mid}..{hi}] is sorted and {value} < {target} <= {last}: keep the right half")
                lo = mid + 1
            else:
                t.note(f"a[{mid}..{hi}] is sorted but {target} is not between {value} and {last}: keep the left half")
                hi = mid - 1
        for i in range(old_lo, old_hi + 1):
            if i < lo or i > hi:
                a.mark(i, "rejected")
        a.range("search", lo, hi)
    a.pointer("mid", -1)
    a.range("sorted half", 0, -1)
    t.note("The search range is empty: the target is not in the array")
    return -1


def run(input: dict, t: Tracer) -> None:
    rotated_search(t.array("a", input["values"]), t, input["target"])
