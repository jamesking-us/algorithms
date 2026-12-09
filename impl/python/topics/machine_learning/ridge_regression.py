"""Ridge and lasso regression: least squares with a price on large coefficients, fitted for a range of prices."""

from algoviz import TracedGrid, TracedPlane, TracedPlot, Tracer

SAMPLES = 41


def features(x: float, degree: int) -> list[float]:
    """1, x, x², ..., x^degree: a polynomial in x is a linear model in these."""
    row = [1.0]
    for _ in range(degree):
        row.append(row[-1] * x)
    return row


def power_of_ten(exponent: int) -> float:
    """10^exponent by repeated multiplication or division, the same way in every language."""
    value = 1.0
    for _ in range(exponent):
        value *= 10.0
    for _ in range(-exponent):
        value /= 10.0
    return value


def solve(a: list[list[float]], b: list[float]) -> list[float]:
    """Solve a·w = b by Gaussian elimination with partial pivoting. `a` and `b` are overwritten."""
    n = len(b)
    for col in range(n):
        pivot = col
        for r in range(col + 1, n):
            if abs(a[r][col]) > abs(a[pivot][col]):
                pivot = r
        a[col], a[pivot] = a[pivot], a[col]
        b[col], b[pivot] = b[pivot], b[col]
        for r in range(col + 1, n):
            factor = a[r][col] / a[col][col]
            for c in range(col, n):
                a[r][c] -= factor * a[col][c]
            b[r] -= factor * b[col]
    w = [0.0] * n
    for r in range(n - 1, -1, -1):
        total = b[r]
        for c in range(r + 1, n):
            total -= a[r][c] * w[c]
        w[r] = total / a[r][r]
    return w


def fit_ridge(rows: list[list[float]], ys: list[float], penalty: float) -> list[float]:
    """Minimise ½·Σ(y - w·row)² + ½·penalty·Σ w_j² (j ≥ 1) exactly, by solving (XᵀX + penalty·I')·w = Xᵀy.

    I' is the identity with a 0 for the intercept: the intercept is not shrunk.
    """
    size = len(rows[0])
    a = [[0.0] * size for _ in range(size)]
    b = [0.0] * size
    for j in range(size):
        for k in range(size):
            for i in range(len(rows)):
                a[j][k] += rows[i][j] * rows[i][k]
        for i in range(len(rows)):
            b[j] += rows[i][j] * ys[i]
        if j > 0:
            a[j][j] += penalty
    return solve(a, b)


def soft_threshold(value: float, amount: float) -> float:
    """Move value towards zero by amount, stopping at zero."""
    if value > amount:
        return value - amount
    if value < -amount:
        return value + amount
    return 0.0


def fit_lasso(rows: list[list[float]], ys: list[float], penalty: float, sweeps: int) -> list[float]:
    """Minimise ½·Σ(y - w·row)² + penalty·Σ|w_j| (j ≥ 1) by coordinate descent.

    Each coordinate in turn is set to its best value with the others held fixed; for the
    penalised ones that is the least-squares value pulled towards zero, and exactly zero if it
    is small. Sweeps stop when no coefficient moves by more than 1e-12.
    """
    size = len(rows[0])
    w = [0.0] * size
    residuals = list(ys)  # what the current coefficients leave unexplained
    for _ in range(sweeps):
        largest = 0.0
        for j in range(size):
            # rho: how well column j explains what the other coefficients leave over.
            rho = 0.0
            norm = 0.0
            for i in range(len(rows)):
                rho += rows[i][j] * (residuals[i] + rows[i][j] * w[j])
                norm += rows[i][j] * rows[i][j]
            if norm == 0.0:
                continue
            updated = rho / norm if j == 0 else soft_threshold(rho, penalty) / norm
            change = updated - w[j]
            for i in range(len(rows)):
                residuals[i] -= rows[i][j] * change
            largest = max(largest, abs(change))
            w[j] = updated
        if largest < 1e-12:
            break
    return w


def evaluate(w: list[float], x: float) -> float:
    """The polynomial at x, by Horner's rule."""
    value = 0.0
    for j in range(len(w) - 1, -1, -1):
        value = value * x + w[j]
    return value


def curve(plane: TracedPlane, w: list[float]) -> list[tuple[float, float]]:
    line = []
    for s in range(SAMPLES):
        x = plane.x_min() + (plane.x_max() - plane.x_min()) * s / (SAMPLES - 1)
        line.append((x, evaluate(w, x)))
    return line


def regularised_fits(
    plane: TracedPlane, table: TracedGrid, chart: TracedPlot, t: Tracer, xs: list[float], ys: list[float],
    degree: int, kind: str, exponents: list[int], sweeps: int,
) -> list[list[float]]:
    """Fit once for each penalty 10^e, from the smallest. Return the coefficients of every fit."""
    rows = [features(x, degree) for x in xs]
    fits = []
    for f in range(len(exponents)):
        penalty = power_of_ten(exponents[f])
        t.set("lambda", penalty)
        w = fit_ridge(rows, ys, penalty) if kind == "ridge" else fit_lasso(rows, ys, penalty, sweeps)
        fits.append(w)
        for j in range(degree + 1):
            table.set_real(f, j, w[j])
        for j in range(1, degree + 1):
            chart.add("w" + str(j), exponents[f], w[j])
        plane.path("fit", curve(plane, w), state="path")
        error = 0.0
        for i in range(len(xs)):
            miss = ys[i] - evaluate(w, xs[i])
            error += miss * miss
        t.set("training error", error / len(xs))
    return fits


def run(input: dict, t: Tracer) -> None:
    t.legend("path", "Fit")
    plane = t.plane("data", input["plane"])
    xs = []
    ys = []
    for x, y in input["points"]:
        plane.add(float(x), float(y))
        xs.append(float(x))
        ys.append(float(y))
    degree = input["degree"]
    exponents = input["exponents"]
    table = t.table("coefficients", ["10^" + str(e) for e in exponents], ["w" + str(j) for j in range(degree + 1)])
    chart = t.plot("shrinkage", ["w" + str(j) for j in range(1, degree + 1)], "log10 lambda", "coefficient")
    t.set("penalty", input["kind"])
    regularised_fits(plane, table, chart, t, xs, ys, degree, input["kind"], exponents, input["sweeps"])
