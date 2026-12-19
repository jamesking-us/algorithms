"""Kahan summation: carry the low-order part that each floating-point addition rounds away in a second variable,
the compensation, and feed it back into the next addition. Compared with adding naively, adding the smallest
first and adding in pairs, against the exact sum.

The terms are whole numbers, so every sum the doubles produce is a whole number too, and the exact sum is
computed with 64-bit integers. Doubles hold every whole number up to 2^53 exactly; above it they are 2 apart."""

from algoviz import Tracer


def pairwise(values: list[float], lo: int, hi: int) -> float:
    """The sum of values[lo:hi], as the sum of its two halves."""
    if hi - lo == 1:
        return values[lo]
    mid = (lo + hi) // 2
    left = pairwise(values, lo, mid)
    right = pairwise(values, mid, hi)
    return left + right


def smallest_first(terms: list[int]) -> list[int]:
    """The terms in order of size, smallest first, ties in their original order (insertion sort)."""
    order = list(terms)
    for i in range(1, len(order)):
        k = i
        while k > 0 and abs(order[k - 1]) > abs(order[k]):
            order[k - 1], order[k] = order[k], order[k - 1]
            k -= 1
    return order


def summation(terms: list[int], t: Tracer) -> list[int]:
    """Add the terms four ways and return the error of each (naive, smallest first, pairwise and Kahan), and last
    the error of the double nearest to the exact sum."""
    n = len(terms)
    chart = t.plot("running error", ["naive", "smallest first", "Kahan", "compensation"], "terms added",
                   "computed - exact", steps=["naive", "smallest first", "Kahan", "compensation"])
    table = t.table("results", ["naive", "smallest first", "pairwise", "Kahan", "nearest double"], ["error"])
    ordered = smallest_first(terms)
    exact = 0  # the true running sum, in 64-bit integers
    exact_sorted = 0
    naive = 0.0
    sorted_sum = 0.0
    total = 0.0  # Kahan's running sum
    c = 0.0  # Kahan's compensation: minus the part of the sum that has been rounded away
    for i in range(n):
        x = float(terms[i])
        exact += terms[i]
        exact_sorted += ordered[i]
        naive = naive + x
        sorted_sum = sorted_sum + float(ordered[i])
        y = x - c  # the term, corrected by what the last addition lost
        s = total + y  # big + small: the low bits of y are lost here
        c = (s - total) - y  # (what was really added) - (what we meant to add)
        total = s
        chart.add("naive", i + 1, int(naive) - exact)
        chart.add("smallest first", i + 1, int(sorted_sum) - exact_sorted)
        chart.add("Kahan", i + 1, int(total) - exact)
        chart.add("compensation", i + 1, -int(c))
    in_pairs = pairwise([float(v) for v in terms], 0, n)
    results = [int(naive), int(sorted_sum), int(in_pairs), int(total)]
    errors = []
    for row in range(4):
        error = results[row] - exact
        errors.append(error)
        table.set(row, 0, error)
        table.mark(row, 0, "done" if error == 0 else "rejected")
    nearest = int(float(exact))  # the exact sum rounded once: the best any sum of doubles can return
    table.set(4, 0, nearest - exact)
    t.set("exact sum", str(exact))
    errors.append(nearest - exact)
    return errors


def run(input: dict, t: Tracer) -> None:
    t.legend("done", "Exact")
    t.legend("rejected", "Off")
    terms = input["terms"]
    t.note(f"Add {len(terms)} whole numbers in doubles. Up to 2^53 = 9007199254740992 doubles are 1 apart, above it "
           "2 apart, and so on: a sum that falls between two doubles is rounded to the nearer one")
    errors = summation(terms, t)
    t.set("naive error", errors[0])
    t.set("Kahan error", errors[3])
    t.note(f"Off by: naive {errors[0]}, smallest first {errors[1]}, pairwise {errors[2]}, Kahan {errors[3]}")
    if errors[4] == 0:
        t.note("The exact sum is itself a double, so a perfect method would be off by 0")
    else:
        t.note(f"The exact sum falls between two doubles: the nearer is off by {errors[4]}, and no method can do better")
    if errors[3] != errors[4]:
        size = sum(abs(v) for v in terms)
        t.note(f"Kahan's promise is an error of about two roundings of the sum of the sizes of the terms, {size} here, "
               "not of the sum itself: when terms cancel, the compensation is rounded away too")
