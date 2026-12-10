"""QR decomposition by Gram-Schmidt: factor A into Q, whose columns are orthonormal, times an upper triangle R.

Take the columns of A in order. Scale the first to length 1: that is q1, and its old length is r11.
Subtract from every later column its component along q1, recording the amounts in the first row of R.
What is left of the second column is perpendicular to q1; scale it to length 1 for q2, and so on. This
is the modified form, which removes each q from the remaining columns as soon as it is known, and loses
less orthogonality to rounding than the classical form, which projects each column onto all earlier q
at once.
"""

from algoviz import TracedGrid, TracedPlane, Tracer

EPSILON = 1e-9  # a column shorter than this, once the earlier directions are removed, counts as zero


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


def show_column(plane: TracedPlane | None, q: TracedGrid, k: int, state: str) -> None:
    """Draw column k of q as an arrow from the origin (only when the columns live in the plane)."""
    if plane is not None:
        plane.path(f"column {k + 1}", [(0.0, 0.0), (q.real_value(0, k), q.real_value(1, k))], state=state)


def gram_schmidt(q: TracedGrid, r: TracedGrid, plane: TracedPlane | None, t: Tracer) -> bool:
    """Factor in place: q holds A on entry and Q on return, and r receives R.

    Return False if the columns are linearly dependent, so that some column has nothing left once the
    directions before it are removed."""
    m = q.rows()
    n = q.cols()
    for k in range(n):
        # The length of what is left of column k.
        total = 0.0
        for i in range(m):
            entry = q.get_real(i, k)
            total += entry * entry
        length = square_root(total)
        r.set_real(k, k, length)
        if length < EPSILON:
            r.mark(k, k, "rejected")
            t.note(f"Column {k + 1} is a combination of the columns before it: nothing is left to scale")
            return False
        for i in range(m):
            entry = q.get_real(i, k)
            q.set_real(i, k, entry / length)
        for i in range(m):
            q.mark(i, k, "done")
        show_column(plane, q, k, "done")
        # Remove the direction q_k from every later column, recording how much of it each had.
        for j in range(k + 1, n):
            dot = 0.0
            for i in range(m):
                unit = q.real_value(i, k)
                entry = q.get_real(i, j)
                dot += unit * entry
            r.set_real(k, j, dot)
            for i in range(m):
                unit = q.real_value(i, k)
                entry = q.real_value(i, j)
                q.set_real(i, j, entry - dot * unit)
            show_column(plane, q, j, "active")
    return True


def check_orthonormal(q: TracedGrid, product: TracedGrid) -> float:
    """Fill product with QᵀQ, which is the identity when the columns of Q are orthonormal; return the largest
    distance of any entry from the identity's."""
    m = q.rows()
    n = q.cols()
    worst = 0.0
    for a in range(n):
        for b in range(n):
            dot = 0.0
            for i in range(m):
                dot += q.real_value(i, a) * q.real_value(i, b)
            product.set_real(a, b, dot)
            expected = 1.0 if a == b else 0.0
            worst = max(worst, abs(dot - expected))
    return worst


def run(input: dict, t: Tracer) -> None:
    t.legend("done", "Orthonormal")
    matrix = input["matrix"]
    m = len(matrix)
    n = len(matrix[0])
    rows = [str(i + 1) for i in range(m)]
    columns = [str(j + 1) for j in range(n)]
    t.grid("A", {"values": matrix, "row_labels": rows, "col_labels": columns})
    q = t.grid("Q", {"values": matrix, "row_labels": rows, "col_labels": columns})
    r = t.table("R", columns, columns)
    for i in range(n):
        for j in range(i):
            r.set_real(i, j, 0.0)  # R is upper triangular: nothing below the diagonal
    plane = None
    if m == 2 and "plane" in input:
        plane = t.plane("columns", input["plane"])
        for j in range(n):
            plane.path(f"A column {j + 1}", [(0.0, 0.0), (float(matrix[0][j]), float(matrix[1][j]))])
            show_column(plane, q, j, "active")
    if gram_schmidt(q, r, plane, t):
        product = t.table("QᵀQ", columns, columns)
        worst = check_orthonormal(q, product)
        t.set("largest error in QᵀQ", worst)
        t.note("QᵀQ is the identity: the columns of Q are orthonormal, and A = QR")
