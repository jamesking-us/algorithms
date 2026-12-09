"""Jump search: jump ahead in blocks of about the square root of n, then scan one block."""

from algoviz import TracedArray, Tracer


def integer_sqrt(n: int) -> int:
    """The largest r with r * r <= n, counted up exactly so every language agrees."""
    r = 0
    while (r + 1) * (r + 1) <= n:
        r += 1
    return r


def binary_search_probes(a: TracedArray, target: int) -> int:
    """How many elements binary search would read to find target, untraced, for comparison."""
    lo, hi = 0, a.size() - 1
    probes = 0
    while lo <= hi:
        mid = lo + (hi - lo) // 2
        probes += 1
        if a.peek(mid) == target:
            break
        if a.peek(mid) < target:
            lo = mid + 1
        else:
            hi = mid - 1
    return probes


def jump_search(a: TracedArray, t: Tracer, target: int) -> int:
    """Return an index of target in the sorted array a, or -1 if it is absent."""
    t.set("target", target)
    t.set("binary search probes", binary_search_probes(a, target))
    n = a.size()
    if n == 0:
        return -1
    step = max(integer_sqrt(n), 1)
    t.set("step", step)
    probes = 0

    # Jump: look at the last element of each block until it is not less than the target.
    start, end = 0, min(step, n)
    a.range("block", start, end - 1)
    a.pointer("jump", end - 1)
    probes += 1
    t.set("probes", probes)
    while a.get(end - 1) < target:
        a.mark(end - 1, "rejected")  # the whole block is smaller than the target
        start = end
        if start >= n:
            a.pointer("jump", -1)
            a.range("block", 1, 0)
            t.note("Every block ends below the target: it is not in the array")
            return -1
        end = min(start + step, n)
        a.range("block", start, end - 1)
        a.pointer("jump", end - 1)
        probes += 1
        t.set("probes", probes)
    a.pointer("jump", -1)

    # Scan: the target, if present, is in this block.
    for i in range(start, end):
        a.pointer("scan", i)
        probes += 1
        t.set("probes", probes)
        value = a.get(i)
        if value == target:
            a.mark(i, "path")
            return i
        if value > target:
            break
        a.mark(i, "rejected")
    a.pointer("scan", -1)
    t.note("The scan passed the target's place: it is not in the array")
    return -1


def run(input: dict, t: Tracer) -> None:
    jump_search(t.array("a", input["values"]), t, input["target"])
