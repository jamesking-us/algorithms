"""LU decomposition: factor a matrix into a lower and an upper triangle once, then solve with it by substitution.

Doolittle's form with partial pivoting: elimination turns A into the upper triangle U, the multiplier
used to clear each entry is kept in the lower triangle L, and the rows are reordered so that each pivot
is the largest available. Then PA = LU, and Ax = b is solved as Ly = Pb (forward substitution) followed
by Ux = y (back substitution). A second right-hand side costs only the two substitutions.
"""

from algoviz import TracedArray, TracedGrid, Tracer

EPSILON = 1e-9  # a pivot smaller than this counts as zero


def swap_rows(m: TracedGrid, a: int, b: int, columns: int) -> None:
    """Exchange the first `columns` entries of rows a and b."""
    for j in range(columns):
        upper = m.real_value(a, j)
        lower = m.real_value(b, j)
        m.set_real(a, j, lower)
        m.set_real(b, j, upper)


def decompose(u: TracedGrid, l: TracedGrid, order: TracedArray, t: Tracer) -> bool:
    """Factor in place: u holds A on entry and U on return, l receives L, and order[i] is the equation now in row i.

    Return False if the matrix is singular (no pivot can be found for some column)."""
    n = u.rows()
    for i in range(n):
        l.set_real(i, i, 1.0)  # Doolittle's choice: L has ones on its diagonal
    for k in range(n):
        # Partial pivoting: of the entries in column k on or below the diagonal, take the largest in size.
        pivot_row = k
        largest = abs(u.get_real(k, k))
        for i in range(k + 1, n):
            size = abs(u.get_real(i, k))
            if size > largest:
                pivot_row, largest = i, size
        if largest < EPSILON:
            for i in range(k, n):
                u.mark(i, k, "rejected")
            t.note(f"Column {k + 1} has no usable pivot: the matrix is singular and has no LU factors with a nonzero diagonal")
            return False
        if pivot_row != k:
            t.note(f"Swap rows {k + 1} and {pivot_row + 1}, in U and in the part of L already filled")
            swap_rows(u, k, pivot_row, n)
            swap_rows(l, k, pivot_row, k)
            order.swap(k, pivot_row)
        u.mark(k, k, "pivot")
        pivot = u.real_value(k, k)
        # Clear column k below the pivot, and remember each multiplier in L.
        for i in range(k + 1, n):
            factor = u.get_real(i, k) / pivot
            l.set_real(i, k, factor)
            for j in range(k + 1, n):
                above = u.get_real(k, j)
                here = u.get_real(i, j)
                u.set_real(i, j, here - factor * above)
            u.set_real(i, k, 0.0)
        u.mark(k, k, "done")
    return True


def solve(u: TracedGrid, l: TracedGrid, order: TracedArray, vectors: TracedGrid) -> list[float]:
    """Solve with the factors. vectors has columns b, Pb, y and x, one row per equation; b is filled in."""
    n = u.rows()
    for i in range(n):
        source = order.get(i) - 1
        entry = vectors.get_real(source, 0)
        vectors.set_real(i, 1, entry)  # Pb: b in the pivoted order
    # Forward substitution, Ly = Pb, top row first. L has ones on its diagonal, so nothing is divided.
    for i in range(n):
        total = vectors.get_real(i, 1)
        for j in range(i):
            entry = l.get_real(i, j)
            known = vectors.get_real(j, 2)
            total -= entry * known
        vectors.set_real(i, 2, total)
    # Back substitution, Ux = y, bottom row first.
    x = [0.0] * n
    for i in range(n - 1, -1, -1):
        total = vectors.get_real(i, 2)
        for j in range(i + 1, n):
            entry = u.get_real(i, j)
            known = vectors.get_real(j, 3)
            total -= entry * known
        x[i] = total / u.get_real(i, i)
        vectors.set_real(i, 3, x[i])
        vectors.mark(i, 3, "done")
    return x


def run(input: dict, t: Tracer) -> None:
    matrix = input["matrix"]
    n = len(matrix)
    labels = [str(i + 1) for i in range(n)]
    u = t.grid("U", {"values": matrix, "row_labels": labels, "col_labels": labels})
    l = t.table("L", labels, labels)
    order = t.array("order", [i + 1 for i in range(n)])
    vectors = t.table("vectors", labels, ["b", "Pb", "y", "x"])
    for i in range(n):
        vectors.set_real(i, 0, float(input["b"][i]))
    if decompose(u, l, order, t):
        solve(u, l, order, vectors)
