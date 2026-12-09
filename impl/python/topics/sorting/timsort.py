"""Timsort: find the runs that are already in order, then merge them, keeping the stack of runs balanced."""

from algoviz import TracedArray, Tracer

Run = tuple[int, int]  # where a run starts, and its length


def timsort(a: TracedArray, t: Tracer, min_run: int) -> None:
    """Sort a. Stable: equal values keep their order. Runs shorter than min_run are extended to it.

    CPython and Java choose min_run between 32 and 64 from the length of the array.
    """
    n = a.size()
    buffer = t.array("buffer", [0] * n)  # scratch space for merging, empty between merges
    buffer.extent(0, n)
    runs: list[Run] = []  # the stack: runs[0] is at the bottom and starts at index 0, each run starts where the one below ends
    lo = 0
    if n > 0:
        a.range("rest", 0, n - 1)  # the part of the input that is not in a run yet
    while lo < n:
        length = count_run(a, t, lo)
        a.range(run_name(len(runs)), lo, lo + length - 1)
        forced = min(min_run, n - lo)
        if length < forced:
            t.note(f"Only {length} in order: extend the run to {forced} values by insertion sort")
            a.range(run_name(len(runs)), lo, lo + forced - 1)
            insertion_sort(a, lo, lo + forced - 1, lo + length)
            length = forced
        runs.append((lo, length))
        lo += length
        a.range("rest", lo, n - 1)
        t.set("run lengths", lengths(runs))
        merge_collapse(a, buffer, t, runs)
    if len(runs) > 1:
        t.note("The input is used up: merge the runs that are left, from the top of the stack down")
    while len(runs) > 1:
        k = len(runs) - 2
        if k > 0 and runs[k - 1][1] < runs[k + 1][1]:
            k -= 1
        merge_at(a, buffer, t, runs, k)
    if n > 0:
        a.range(run_name(0), 0, -1)
    for i in range(n):
        a.mark(i, "done")


def count_run(a: TracedArray, t: Tracer, lo: int) -> int:
    """Length of the run that starts at lo. A strictly falling run is reversed, so every run ends up rising."""
    n = a.size()
    hi = lo + 1
    if hi == n:
        return 1
    if a.less(hi, lo):
        # Falling. It must fall strictly: reversing a run that held equal values would swap their order.
        while hi + 1 < n and a.less(hi + 1, hi):
            hi += 1
        t.note(f"Positions {lo} to {hi} fall strictly: reverse them to make a rising run")
        i, j = lo, hi
        while i < j:
            a.swap(i, j)
            i += 1
            j -= 1
    else:
        while hi + 1 < n and not a.less(hi + 1, hi):
            hi += 1
    return hi - lo + 1


def insertion_sort(a: TracedArray, lo: int, hi: int, start: int) -> None:
    """Sort a[lo..hi], given that a[lo..start-1] is sorted already. (Real Timsort finds each place by binary search.)"""
    for i in range(start, hi + 1):
        j = i
        while j > lo and a.less(j, j - 1):
            a.swap(j - 1, j)
            j -= 1


def merge_collapse(a: TracedArray, buffer: TracedArray, t: Tracer, runs: list[Run]) -> None:
    """Merge until, reading down the stack, each run is longer than the one above it
    and longer than the two above it together."""
    while len(runs) > 1:
        k = len(runs) - 2  # runs[k] and runs[k + 1] are the top two
        x, y = runs[k][1], runs[k + 1][1]
        if k > 0 and runs[k - 1][1] <= x + y:
            w = runs[k - 1][1]
            reason = f"Lengths {w}, {x}, {y}: {w} is not more than {x} + {y}"
            if w < y:
                k -= 1  # merge the middle run into the shorter of its neighbours
        elif k > 1 and runs[k - 2][1] <= runs[k - 1][1] + x:
            v, w = runs[k - 2][1], runs[k - 1][1]
            reason = f"Lengths {v}, {w}, {x}: {v} is not more than {w} + {x}"
            if w < y:
                k -= 1
        elif x <= y:
            reason = f"Lengths {x}, {y}: {x} is not more than {y}"
        else:
            break
        t.note(f"{reason}. Merge the {run_name(k)} with the {run_name(k + 1)}")
        merge_at(a, buffer, t, runs, k)


def merge_at(a: TracedArray, buffer: TracedArray, t: Tracer, runs: list[Run], k: int) -> None:
    """Merge runs[k] with runs[k + 1], the run that follows it in the array, and close the gap in the stack."""
    lo, left = runs[k]
    mid, right = runs[k + 1]
    merge(a, buffer, lo, mid, mid + right - 1)
    runs[k] = (lo, left + right)
    del runs[k + 1]
    a.range(run_name(len(runs)), 0, -1)
    for i in range(k, len(runs)):
        a.range(run_name(i), runs[i][0], runs[i][0] + runs[i][1] - 1)
    t.set("run lengths", lengths(runs))


def merge(a: TracedArray, buffer: TracedArray, lo: int, mid: int, hi: int) -> None:
    """Merge the sorted runs a[lo..mid-1] and a[mid..hi]: copy both into the buffer and write them back in order."""
    left, count = mid - lo, hi - lo + 1
    buffer.range("left run", 0, left - 1)
    buffer.range("right run", left, count - 1)
    for i in range(count):
        buffer.set(i, a.get(lo + i))
    i, j, k = 0, left, lo
    while i < left:  # once the left run is used up, what remains of the right run is already in place
        # Take from the right run only if its value is strictly smaller, so equal values keep their order.
        if j < count and buffer.less(j, i):
            a.set(k, buffer.get(j))
            j += 1
        else:
            a.set(k, buffer.get(i))
            i += 1
        k += 1
    buffer.range("left run", 0, -1)
    buffer.range("right run", 0, -1)
    buffer.extent(0, buffer.size())


def run_name(depth: int) -> str:
    """What the run at this height of the stack is called on screen: "1st run" is the bottom one."""
    suffixes = ["st", "nd", "rd"]
    return f"{depth + 1}{suffixes[depth] if depth < 3 else 'th'} run"


def lengths(runs: list[Run]) -> str:
    return ", ".join(str(length) for _, length in runs)


def run(input: dict, t: Tracer) -> None:
    timsort(t.array("a", input["values"]), t, input["min_run"])
