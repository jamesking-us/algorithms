"""Continued fractions: write x as a0 + 1/(a1 + 1/(a2 + ...)), and cut the expansion short for the best
rational approximations of x.

Each term is the whole part of what is left, and the next step expands one over the fractional part.
For a fraction this is Euclid's algorithm. For (P + √D)/Q it stays exact in whole numbers, because
one over such a number is again of that form. The convergents p/q, the expansion cut after each term,
come from p_k = a_k·p_(k−1) + p_(k−2), and likewise for q, and they close in on x from alternate sides.
"""

from algoviz import TracedGrid, TracedPlot, Tracer

TOP, BOTTOM, A, P, Q, VALUE, ERROR = range(7)  # the columns of the table


def square_root(value: float) -> float:
    """The square root by Newton's iteration.

    Written out, with a fixed number of steps, so that all four languages of this site compute
    exactly the same digits. In your own code, call the library's sqrt."""
    if value <= 0.0:
        return 0.0
    root = (value + 1.0) / 2.0  # never below the true root
    for _ in range(60):
        root = (root + value / root) / 2.0
    return root


def whole_root(n: int) -> int:
    """The largest whole number whose square is at most n."""
    s = 0
    while (s + 1) * (s + 1) <= n:
        s += 1
    return s


def add_convergent(table: TracedGrid, chart: TracedPlot, k: int, a: int, convergents: list[list[int]],
                   x: float) -> None:
    """Record term a in row k, and the convergent it completes: p_k = a·p_(k−1) + p_(k−2), likewise q."""
    p_before, q_before = convergents[-1]
    p_two, q_two = convergents[-2]
    p = a * p_before + p_two
    q = a * q_before + q_two
    convergents.append([p, q])
    table.set(k, A, a)
    table.set(k, P, p)
    table.set(k, Q, q)
    value = p / q
    table.set_real(k, VALUE, value)
    chart.add("p/q", k, value)
    table.set_real(k, ERROR, value - x)  # the sign alternates: below x, above, below, ...
    if value == x:
        table.mark(k, VALUE, "path")


def expand_fraction(numerator: int, denominator: int, table: TracedGrid, chart: TracedPlot, t: Tracer) -> list[int]:
    """Return the terms of numerator/denominator (both positive): Euclid's algorithm, keeping the quotients."""
    x = numerator / denominator
    convergents = [[0, 1], [1, 0]]  # p_(−2)/q_(−2) and p_(−1)/q_(−1), which start the recurrence
    terms = []
    top, bottom = numerator, denominator
    k = 0
    while bottom != 0:
        table.set(k, TOP, top)
        table.set(k, BOTTOM, bottom)
        a = top // bottom  # the whole part of top/bottom
        terms.append(a)
        add_convergent(table, chart, k, a, convergents, x)
        top, bottom = bottom, top - a * bottom  # one over the fractional part: bottom/(top mod bottom)
        k += 1
    t.note(f"The remainder is 0 after {k} terms: a fraction has a finite expansion, and its last convergent is "
           f"the fraction in lowest terms")
    return terms


def expand_quadratic(p0: int, d: int, q0: int, count: int, table: TracedGrid, chart: TracedPlot,
                     t: Tracer) -> list[int]:
    """Return the first count terms of (p0 + √d)/q0.

    d is not a perfect square, q0 > 0 divides d − p0², and the number is √d itself (p0 = 0, q0 = 1) or
    reduced (above 1, with its conjugate (p0 − √d)/q0 between −1 and 0). Then every P and Q stays positive."""
    x = (p0 + square_root(d)) / q0
    s = whole_root(d)
    convergents = [[0, 1], [1, 0]]
    terms = []
    p, q = p0, q0
    for k in range(count):
        table.set(k, TOP, p)
        table.set(k, BOTTOM, q)
        a = (p + s) // q  # the whole part of (p + √d)/q, since √d lies between s and s + 1
        terms.append(a)
        add_convergent(table, chart, k, a, convergents, x)
        # (p + √d)/q − a = (√d − (a·q − p))/q, and one over it is (a·q − p + √d) / ((d − (a·q − p)²)/q).
        p = a * q - p
        q = (d - p * p) // q
    t.note("The terms of a quadratic irrational repeat for ever: Lagrange's theorem")
    return terms


def count_terms(numerator: int, denominator: int) -> int:
    """How many terms a fraction has, so that the table has a row for each."""
    count = 0
    while denominator != 0:
        numerator, denominator = denominator, numerator % denominator
        count += 1
    return count


def run(input: dict, t: Tracer) -> None:
    t.legend("path", "Exactly x")
    chart = t.plot("convergents", ["p/q", "x"], "k", "value")
    if "numerator" in input:
        numerator, denominator = input["numerator"], input["denominator"]
        x = numerator / denominator
        rows = count_terms(numerator, denominator)
        top, bottom = "dividend", "divisor"
    else:
        x = (input["P"] + square_root(input["D"])) / input["Q"]
        rows = input["terms"]
        top, bottom = "P", "Q"
    t.set("x", x)
    chart.add("x", 0, x)
    chart.add("x", rows - 1, x)
    table = t.table("expansion", [str(k) for k in range(rows)], [top, bottom, "a", "p", "q", "p/q", "p/q - x"])
    if "numerator" in input:
        expand_fraction(numerator, denominator, table, chart, t)
    else:
        expand_quadratic(input["P"], input["D"], input["Q"], rows, table, chart, t)
