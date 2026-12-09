"""Horner's method: evaluate a polynomial with one multiplication and one addition per coefficient.

Written out, 2x³ − 6x² + 2x − 1 is ((2x − 6)x + 2)x − 1: start with the leading coefficient, then
repeatedly multiply by x and add the next one. The running values are also the coefficients of the
quotient when the polynomial is divided by (x − c), which is why the same table is called synthetic division.
"""

from algoviz import TracedArray, TracedGrid, Tracer


def horner(coefficients: TracedArray, c: int, division: TracedGrid, t: Tracer) -> int:
    """Return p(c). coefficients holds the polynomial's coefficients, the highest power first.

    Row 0 of the division table receives each running value times c, carried to the next column;
    row 1 receives the running values. All but the last of these are the quotient of p(x) / (x − c),
    and the last is the remainder, p(c).
    """
    running = 0
    multiplications = 0
    for i in range(coefficients.size()):
        coefficients.pointer("next", i)
        carried = running * c
        if i > 0:
            multiplications += 1
            division.set(0, i, carried)
        running = carried + coefficients.get(i)
        division.set(1, i, running)
        coefficients.mark(i, "done")
        t.set("value", running)
        t.set("multiplications", multiplications)
    coefficients.pointer("next", -1)
    return running


def divisor(c: int) -> str:
    """x − c as text: "x − 3", or "x + 2" when c is −2."""
    return f"x − {c}" if c >= 0 else f"x + {-c}"


def run(input: dict, t: Tracer) -> None:
    values = input["coefficients"]
    c = input["x"]
    n = len(values)
    powers = []
    for i in range(n):
        power = n - 1 - i
        powers.append("1" if power == 0 else "x" if power == 1 else f"x^{power}")
    coefficients = t.array("coefficients", values)
    division = t.table("division", [f"carried × {c}", "running value"], powers)
    t.set("x", c)
    result = horner(coefficients, c, division, t)
    for i in range(n - 1):
        division.mark(1, i, "path")
    division.mark(1, n - 1, "target")
    if result == 0:
        t.note(f"p({c}) = 0, so {divisor(c)} divides p exactly: the other running values are the quotient's coefficients")
    else:
        t.note(f"p({c}) = {result}. It is also the remainder when p is divided by {divisor(c)}; the other running values are the quotient")
