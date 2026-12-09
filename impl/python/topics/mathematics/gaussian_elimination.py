"""Gaussian elimination: solve a system of linear equations by clearing one column at a time, in whole numbers."""

from algoviz import TracedGrid, Tracer


def swap_rows(m: TracedGrid, a: int, b: int) -> None:
    """Exchange two equations. The system keeps the same solutions."""
    for j in range(m.cols()):
        upper = m.value(a, j)
        lower = m.value(b, j)
        m.set(a, j, lower)
        m.set(b, j, upper)


def fraction_text(numerator: int, denominator: int) -> str:
    """The fraction in lowest terms, such as -3/2, or as a whole number when the denominator is 1."""
    a, b = abs(numerator), abs(denominator)
    while b != 0:
        a, b = b, a % b
    sign = -1 if (numerator < 0) != (denominator < 0) else 1
    top, bottom = sign * (abs(numerator) // a), abs(denominator) // a
    return str(top) if bottom == 1 else f"{top}/{bottom}"


def solve(m: TracedGrid, names: list[str], t: Tracer) -> list[str] | None:
    """Solve n equations in n unknowns. Row i of m holds the coefficients of equation i, then its right-hand side.

    Return the unknowns as fractions in lowest terms, or None if the equations do not have exactly one
    solution. Every step stays in whole numbers (Bareiss's form of elimination), so nothing is rounded.
    """
    n = m.rows()
    previous = 1  # the pivot of the step before; every entry a step computes is divisible by it
    for k in range(n):
        # Partial pivoting: of the entries in column k on or below the diagonal, take the largest in size.
        pivot_row = k
        largest = abs(m.get(k, k))
        for i in range(k + 1, n):
            size = abs(m.get(i, k))
            if size > largest:
                pivot_row, largest = i, size
        if largest == 0:
            for i in range(k, n):
                m.mark(i, k, "rejected")
            t.note(f"No equation is left to fix {names[k]}: the system does not have exactly one solution")
            return None
        if pivot_row != k:
            t.note(f"Swap rows {k + 1} and {pivot_row + 1} to bring {m.value(pivot_row, k)} onto the diagonal")
            swap_rows(m, k, pivot_row)
        m.mark(k, k, "pivot")
        pivot = m.value(k, k)

        # Clear column k below the pivot: pivot times the row, minus the row's own entry times the pivot row.
        for i in range(k + 1, n):
            factor = m.get(i, k)
            for j in range(k + 1, n + 1):
                above = m.get(k, j)
                here = m.get(i, j)
                m.set(i, j, (pivot * here - factor * above) // previous)  # the division leaves no remainder
            m.set(i, k, 0)
        previous = pivot

    # Back-substitution, last equation first. The last pivot is a common denominator for every unknown.
    common = m.value(n - 1, n - 1)
    numerators = [0] * n  # unknown i is numerators[i] / common
    solution = [""] * n
    for i in range(n - 1, -1, -1):
        total = common * m.get(i, n)
        for j in range(i + 1, n):
            total -= m.get(i, j) * numerators[j]  # move the unknowns already found to the right-hand side
        numerators[i] = total // m.get(i, i)  # again without remainder
        m.mark(i, i, "done")
        solution[i] = fraction_text(numerators[i], common)
        t.set(names[i], solution[i])
    return solution


def run(input: dict, t: Tracer) -> None:
    m = t.grid("matrix", input["system"])
    solve(m, input["system"]["col_labels"], t)
