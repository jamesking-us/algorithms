"""Maximum subarray by divide and conquer: the best run lies in the left half, the right half, or across the middle."""

from algoviz import TracedArray, Tracer


def max_subarray(a: TracedArray, t: Tracer) -> tuple[int, int, int]:
    """Return (lo, hi, total): a[lo..hi] has the largest sum of any non-empty run in a."""
    lo, hi, total = best_in(a, t, 0, a.size() - 1)
    a.range("subarray", 0, -1)
    a.range("crossing", 0, -1)
    a.range("best", lo, hi)
    for i in range(lo, hi + 1):
        a.mark(i, "path")
    t.set("best sum", total)
    return lo, hi, total


def best_in(a: TracedArray, t: Tracer, lo: int, hi: int) -> tuple[int, int, int]:
    """The run with the largest sum inside a[lo..hi], as (start, end, sum)."""
    t.enter("best", lo=lo, hi=hi)
    a.range("subarray", lo, hi)
    if lo == hi:
        answer = (lo, lo, a.get(lo))  # one value: the only run there is
        t.exit()
        return answer
    mid = (lo + hi) // 2
    left = best_in(a, t, lo, mid)
    right = best_in(a, t, mid + 1, hi)
    a.range("subarray", lo, hi)
    crossing = best_crossing(a, lo, mid, hi)
    t.set("left best", left[2])
    t.set("crossing best", crossing[2])
    t.set("right best", right[2])
    answer = left  # on a tie, left beats crossing and crossing beats right
    if crossing[2] > answer[2]:
        answer = crossing
    if right[2] > answer[2]:
        answer = right
    a.range("crossing", 0, -1)
    t.exit()
    return answer


def best_crossing(a: TracedArray, lo: int, mid: int, hi: int) -> tuple[int, int, int]:
    """The best run that contains both a[mid] and a[mid + 1]: the best end leftwards plus the best end rightwards."""
    a.pointer("mid", mid)
    total = 0
    left_sum = 0
    start = mid
    for i in range(mid, lo - 1, -1):
        total += a.get(i)
        if i == mid or total > left_sum:  # the run must hold a[mid], so its first sum always counts
            left_sum = total
            start = i
            a.range("crossing", start, mid)
    total = 0
    right_sum = 0
    end = mid + 1
    for j in range(mid + 1, hi + 1):
        total += a.get(j)
        if j == mid + 1 or total > right_sum:
            right_sum = total
            end = j
            a.range("crossing", start, end)
    a.pointer("mid", -1)
    return start, end, left_sum + right_sum


def run(input: dict, t: Tracer) -> None:
    max_subarray(t.array("values", input["values"]), t)
