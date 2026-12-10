"""The k-th smallest of two sorted arrays: compare the (k/2)-th candidates of each and discard up to k/2
values that cannot be the answer, until k is 1 or one array runs out."""

from algoviz import TracedArray, Tracer


def kth_smallest(a: TracedArray, b: TracedArray, t: Tracer, k: int) -> int:
    """Return the k-th smallest value (k from 1) of the sorted arrays a and b together."""
    i, j = 0, 0  # a[..i-1] and b[..j-1] are discarded: all of them are among the k-1 smallest
    t.set("k", k)
    a.range("candidates", i, a.size() - 1)
    b.range("candidates", j, b.size() - 1)
    while True:
        if i == a.size():
            t.note(f"a is used up: the answer is the {ordinal(k)} value left in b")
            b.mark(j + k - 1, "path")
            return b.get(j + k - 1)
        if j == b.size():
            t.note(f"b is used up: the answer is the {ordinal(k)} value left in a")
            a.mark(i + k - 1, "path")
            return a.get(i + k - 1)
        if k == 1:
            front = a.get(i)
            other = b.get(j)
            t.note("k is 1: the answer is the smaller of the two front values")
            if front <= other:
                a.mark(i, "path")
                return front
            b.mark(j, "path")
            return other
        half = k // 2
        # Look k/2 values into each array, or at its last value if it is shorter.
        p = min(i + half, a.size()) - 1
        q = min(j + half, b.size()) - 1
        a.pointer("probe", p)
        b.pointer("probe", q)
        x = a.get(p)
        y = b.get(q)
        if x <= y:
            # Only a[i..p-1] and values in b[j..q-1] can come before a[p]: at most k - 2 of them, so a[p]
            # and everything before it are among the k - 1 smallest and none of them is the k-th.
            t.note(f"{x} <= {y}: a[{i}..{p}] are all among the smallest {k - 1}; discard them")
            for s in range(i, p + 1):
                a.mark(s, "rejected")
            k -= p - i + 1
            i = p + 1
            a.range("candidates", i, a.size() - 1)
        else:
            t.note(f"{y} < {x}: b[{j}..{q}] are all among the smallest {k - 1}; discard them")
            for s in range(j, q + 1):
                b.mark(s, "rejected")
            k -= q - j + 1
            j = q + 1
            b.range("candidates", j, b.size() - 1)
        t.set("k", k)
        a.pointer("probe", -1)
        b.pointer("probe", -1)


def ordinal(k: int) -> str:
    """1st, 2nd, 3rd, 4th, ..., 11th, 12th, 13th, ..., 21st."""
    if k % 100 in (11, 12, 13):
        return f"{k}th"
    return f"{k}" + {1: "st", 2: "nd", 3: "rd"}.get(k % 10, "th")


def run(input: dict, t: Tracer) -> None:
    a = t.array("a", input["a"])
    b = t.array("b", input["b"])
    kth_smallest(a, b, t, input["k"])
