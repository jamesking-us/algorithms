"""Peak finding: binary search on the slope finds a value no smaller than its neighbours, in a row of values
or, column by column, in a grid."""

from algoviz import TracedArray, TracedGrid, Tracer


def find_peak(a: TracedArray, t: Tracer) -> int:
    """Return an index i with a[i] >= a[i - 1] and a[i] >= a[i + 1] (a missing neighbour counts as smaller)."""
    lo, hi = 0, a.size() - 1
    a.range("search", lo, hi)
    while lo < hi:
        mid = lo + (hi - lo) // 2
        a.pointer("mid", mid)
        if a.less(mid, mid + 1):
            # Uphill to the right: walking right from mid must reach a peak before the end.
            t.note(f"a[{mid}] < a[{mid + 1}]: the slope rises, so a peak lies to the right")
            for i in range(lo, mid + 1):
                a.mark(i, "rejected")
            lo = mid + 1
        else:
            # Level or downhill: walking left from mid + 1 must reach a peak at or after lo.
            t.note(f"a[{mid}] >= a[{mid + 1}]: the slope falls, so a peak lies at {mid} or to its left")
            for i in range(mid + 1, hi + 1):
                a.mark(i, "rejected")
            hi = mid
        a.range("search", lo, hi)
    a.pointer("mid", -1)
    a.mark(lo, "path")
    return lo


def find_peak_2d(m: TracedGrid, t: Tracer) -> tuple[int, int]:
    """Return (r, c) whose value is no smaller than the four cells around it."""
    lo, hi = 0, m.cols() - 1
    while True:
        mid = lo + (hi - lo) // 2
        t.set("column", mid)
        # The largest value in the middle column is no smaller than anything above or below it.
        best = 0
        top = m.get(0, mid)
        for r in range(1, m.rows()):
            value = m.get(r, mid)
            if value > top:
                best, top = r, value
        m.mark(best, mid, "active")
        left = m.get(best, mid - 1) if mid > 0 else top
        if left > top:
            t.note(f"{left} on the left beats the column's largest, {top}: a peak lies in the columns to the left")
            for c in range(mid, hi + 1):
                for r in range(m.rows()):
                    m.mark(r, c, "rejected")
            hi = mid - 1
            continue
        right = m.get(best, mid + 1) if mid < m.cols() - 1 else top
        if right > top:
            t.note(f"{right} on the right beats the column's largest, {top}: a peak lies in the columns to the right")
            for c in range(lo, mid + 1):
                for r in range(m.rows()):
                    m.mark(r, c, "rejected")
            lo = mid + 1
            continue
        t.note(f"{top} is the largest in its column and no smaller than its left and right neighbours: a peak")
        m.mark(best, mid, "path")
        return best, mid


def run(input: dict, t: Tracer) -> None:
    if "values" in input:
        find_peak(t.array("a", input["values"]), t)
    else:
        find_peak_2d(t.grid("heights", input["heights"]), t)
