"""Jacobi and Gauss-Seidel iteration: solve Ax = b by solving each equation for its own unknown, over and over.

Equation i gives x_i = (b_i − Σ_(j≠i) a_ij·x_j) / a_ii. Jacobi computes every new x_i from the previous
sweep's values; Gauss-Seidel uses each new value as soon as it has it, so later equations in the same
sweep already see it. Both converge when the matrix is strictly diagonally dominant, and Gauss-Seidel
also whenever it is symmetric positive definite; Gauss-Seidel is usually about twice as fast.
"""

from algoviz import TracedGrid, TracedPlane, TracedPlot, Tracer

JACOBI, GAUSS_SEIDEL = 0, 1  # the columns of the table of unknowns
NAMES = ["Jacobi", "Gauss-Seidel"]


def residual(a: list[list[float]], b: list[float], x: list[float]) -> float:
    """The largest |b_i − (Ax)_i|: how far x is from satisfying the worst of the equations."""
    worst = 0.0
    for i in range(len(b)):
        total = b[i]
        for j in range(len(b)):
            total -= a[i][j] * x[j]
        worst = max(worst, abs(total))
    return worst


def jacobi_sweep(a: list[list[float]], b: list[float], x: TracedGrid) -> list[float]:
    """One Jacobi sweep: every new value is computed from the old ones, and only then are they all written."""
    n = len(b)
    new = [0.0] * n
    for i in range(n):
        total = b[i]
        for j in range(n):
            if j != i:
                known = x.get_real(j, JACOBI)  # last sweep's value, even if x_j has a new one already
                total -= a[i][j] * known
        new[i] = total / a[i][i]
    for i in range(n):
        x.set_real(i, JACOBI, new[i])
    return new


def gauss_seidel_sweep(a: list[list[float]], b: list[float], x: TracedGrid, plane: TracedPlane | None) -> list[float]:
    """One Gauss-Seidel sweep: each new value is written at once, and the equations after it use it."""
    n = len(b)
    new = [0.0] * n
    for i in range(n):
        total = b[i]
        for j in range(n):
            if j != i:
                known = x.get_real(j, GAUSS_SEIDEL)  # the newest value of x_j
                total -= a[i][j] * known
        new[i] = total / a[i][i]
        x.set_real(i, GAUSS_SEIDEL, new[i])
        if plane is not None:  # one unknown changes at a time: a step parallel to an axis
            plane.extend("Gauss-Seidel", x.real_value(0, GAUSS_SEIDEL), x.real_value(1, GAUSS_SEIDEL))
    return new


def iterate(a: list[list[float]], b: list[float], x: TracedGrid, chart: TracedPlot, plane: TracedPlane | None,
            tolerance: float, max_iterations: int, t: Tracer) -> list[int]:
    """Run both methods side by side from the values in x, until each satisfies every equation to within
    tolerance or max_iterations sweeps have been made. Return the sweeps each needed, or −1 if it did not converge."""
    n = len(b)
    values = [[x.real_value(i, method) for i in range(n)] for method in (JACOBI, GAUSS_SEIDEL)]
    running = [True, True]
    sweeps = [-1, -1]
    for method in (JACOBI, GAUSS_SEIDEL):
        chart.add(NAMES[method], 0, residual(a, b, values[method]))
    for k in range(1, max_iterations + 1):
        t.set("iteration", k)
        for method in (JACOBI, GAUSS_SEIDEL):
            if not running[method]:
                continue
            if method == JACOBI:
                values[method] = jacobi_sweep(a, b, x)
                if plane is not None:  # every unknown changes at once: a diagonal step
                    plane.extend("Jacobi", values[method][0], values[method][1])
            else:
                values[method] = gauss_seidel_sweep(a, b, x, plane)
            error = residual(a, b, values[method])
            chart.add(NAMES[method], k, error)
            if error <= tolerance:
                running[method] = False
                sweeps[method] = k
                for i in range(n):
                    x.mark(i, method, "done")
                t.note(f"{NAMES[method]} satisfies every equation to within the tolerance after {k} sweeps")
        if not running[JACOBI] and not running[GAUSS_SEIDEL]:
            return sweeps
    for method in (JACOBI, GAUSS_SEIDEL):
        if running[method]:
            for i in range(n):
                x.mark(i, method, "rejected")
            t.note(f"{NAMES[method]} has not converged after {max_iterations} sweeps")
    return sweeps


def equation_line(row: list[float], rhs: float, plane: TracedPlane) -> list[tuple[float, float]]:
    """The two ends, at the edges of the plane, of the line a·x + b·y = rhs that equation row describes."""
    if abs(row[1]) >= abs(row[0]):
        return [(plane.x_min(), (rhs - row[0] * plane.x_min()) / row[1]),
                (plane.x_max(), (rhs - row[0] * plane.x_max()) / row[1])]
    return [((rhs - row[1] * plane.y_min()) / row[0], plane.y_min()),
            ((rhs - row[1] * plane.y_max()) / row[0], plane.y_max())]


def run(input: dict, t: Tracer) -> None:
    a = [[float(v) for v in row] for row in input["matrix"]]
    b = [float(v) for v in input["b"]]
    n = len(b)
    unknowns = [f"x{i + 1}" for i in range(n)]
    t.grid("equations", {"values": [input["matrix"][i] + [input["b"][i]] for i in range(n)],
                         "row_labels": [str(i + 1) for i in range(n)], "col_labels": unknowns + ["b"]})
    x = t.table("x", unknowns, NAMES)
    chart = t.plot("residual", NAMES, "sweep", "largest residual")
    plane = None
    if n == 2 and "plane" in input:
        t.legend("frontier", "Jacobi")
        t.legend("path", "Gauss-Seidel")
        plane = t.plane("iterates", input["plane"])
        for i in range(n):
            plane.path(f"equation {i + 1}", equation_line(a[i], b[i], plane))
        plane.path("Jacobi", [(float(input["start"][0]), float(input["start"][1]))], state="frontier")
        plane.path("Gauss-Seidel", [(float(input["start"][0]), float(input["start"][1]))], state="path")
    for i in range(n):
        for method in (JACOBI, GAUSS_SEIDEL):
            x.set_real(i, method, float(input["start"][i]))
    iterate(a, b, x, chart, plane, input["tolerance"], input["max_iterations"], t)
