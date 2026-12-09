"""Two pointers: find two values in a sorted array that add up to a target."""

from algoviz import TracedArray, Tracer


def pair_with_sum(a: TracedArray, t: Tracer, target: int) -> tuple[int, int]:
    """Return indices (left, right), left < right, with a[left] + a[right] == target.

    The array must be sorted. Returns (-1, -1) if no such pair exists.
    """
    t.set("target", target)
    left, right = 0, a.size() - 1
    a.pointer("left", left)
    a.pointer("right", right)
    while left < right:
        total = a.get(left)
        total += a.get(right)
        t.set("sum", total)
        if total == target:
            a.mark(left, "path")
            a.mark(right, "path")
            return left, right
        if total < target:
            a.mark(left, "rejected")  # too small even with the largest value left
            left += 1
            a.pointer("left", left)
        else:
            a.mark(right, "rejected")  # too large even with the smallest value left
            right -= 1
            a.pointer("right", right)
    t.note("The pointers met: no two values add up to the target")
    return -1, -1


def run(input: dict, t: Tracer) -> None:
    pair_with_sum(t.array("a", input["values"]), t, input["target"])
