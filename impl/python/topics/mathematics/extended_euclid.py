"""Extended Euclid: the greatest common divisor of a and b, and whole numbers x and y with a·x + b·y equal to it."""

from algoviz import Tracer

Q, R, X, Y = 0, 1, 2, 3  # the columns of the table


def extended_gcd(a: int, b: int, t: Tracer) -> tuple[int, int, int]:
    """Return (g, x, y) where g is the greatest common divisor of a and b, and a·x + b·y = g.

    Neither number may be negative, and both must be below 2^30."""
    rows = count_divisions(a, b) + 2
    table = t.table("table", [str(i) for i in range(rows)], ["q", "r", "x", "y"])
    # Every row keeps r = a·x + b·y true. The first two rows say so for a and b themselves.
    old_r, old_x, old_y = a, 1, 0
    table.set(0, R, old_r)
    table.set(0, X, old_x)
    table.set(0, Y, old_y)
    r, x, y = b, 0, 1
    table.set(1, R, r)
    table.set(1, X, x)
    table.set(1, Y, y)

    i = 1  # the row that holds r, x and y
    while r != 0:
        q = old_r // r
        # The next row is the row before, minus q times this row. The equation stays true.
        old_r, r = r, old_r - q * r
        old_x, x = x, old_x - q * x
        old_y, y = y, old_y - q * y
        i += 1
        table.set(i, Q, q)
        table.set(i, R, r)
        table.set(i, X, x)
        table.set(i, Y, y)

    # The last row whose remainder is not zero holds the answer.
    table.mark(i - 1, R, "path")
    table.mark(i - 1, X, "path")
    table.mark(i - 1, Y, "path")
    t.note(f"{a} × {old_x} + {b} × {old_y} = {old_r}")
    return old_r, old_x, old_y


def modular_inverse(a: int, modulus: int, t: Tracer) -> int | None:
    """Return the number below modulus that gives 1 when multiplied by a, modulo modulus, or None if there is none."""
    g, _, y = extended_gcd(modulus, a, t)
    if g != 1:
        t.note(f"{a} and {modulus} share the factor {g}, so {a} has no inverse modulo {modulus}")
        return None
    # modulus·x + a·y = 1, and modulo the modulus the first term vanishes: a·y = 1.
    inverse = y % modulus  # y may be negative: bring it into the range 0 to modulus - 1
    t.set("inverse", inverse)
    t.note(f"{a} × {inverse} leaves 1 when divided by {modulus}: {inverse} is the inverse of {a} modulo {modulus}")
    return inverse


def count_divisions(a: int, b: int) -> int:
    """How many divisions Euclid's algorithm makes for a and b, so that the table has a row for each."""
    count = 0
    while b != 0:
        a, b = b, a % b
        count += 1
    return count


def run(input: dict, t: Tracer) -> None:
    if "modulus" in input:
        modular_inverse(input["a"], input["modulus"], t)
    else:
        extended_gcd(input["a"], input["b"], t)
