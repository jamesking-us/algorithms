"""Double descent: test error falls, peaks where the model can just fit the training points, then falls again.

Noisy samples of a curve are fitted with the first p Legendre polynomials, for growing p. Each fit is the
least-squares solution of smallest norm: with fewer features than points that is ordinary least squares,
with more it is the interpolating fit with the smallest weights. It is found by solving the regularised
normal equations with a ridge term so small that it only decides between the interpolating fits.
"""

from algoviz import Prng, TracedPlane, TracedPlot, Tracer, fmath

Matrix = list[list[float]]


def target(x: float) -> float:
    """The curve the data are noisy samples of."""
    return fmath.sin(3.0 * x)


def legendre(x: float, count: int) -> list[float]:
    """The first `count` Legendre polynomials at x, by their three-term recurrence."""
    values = [1.0, x]
    for k in range(1, count - 1):
        values.append(((2 * k + 1) * x * values[k] - k * values[k - 1]) / (k + 1))
    return values[:count]


def solve(a: Matrix, b: list[float]) -> list[float]:
    """Solve a·x = b by Gaussian elimination with partial pivoting. `a` and `b` are overwritten."""
    n = len(b)
    for column in range(n):
        pivot = column
        for row in range(column + 1, n):
            if abs(a[row][column]) > abs(a[pivot][column]):
                pivot = row
        a[column], a[pivot] = a[pivot], a[column]
        b[column], b[pivot] = b[pivot], b[column]
        for row in range(column + 1, n):
            factor = a[row][column] / a[column][column]
            for k in range(column, n):
                a[row][k] -= factor * a[column][k]
            b[row] -= factor * b[column]
    x = [0.0] * n
    for row in range(n - 1, -1, -1):
        total = b[row]
        for k in range(row + 1, n):
            total -= a[row][k] * x[k]
        x[row] = total / a[row][row]
    return x


def fit(features: Matrix, ys: list[float], ridge: float) -> list[float]:
    """The weights w minimising |features·w - ys|² + ridge·|w|².

    As the ridge goes to zero this is the least-squares fit of smallest norm. With no more features than
    points, solve the p by p system (FᵀF + ridge·I)·w = Fᵀy. With more, solve the n by n system
    (F·Fᵀ + ridge·I)·a = y and take w = Fᵀa: the same w, from a smaller and better-behaved system.
    """
    n = len(ys)
    p = len(features[0])
    if p <= n:
        gram = [[0.0] * p for _ in range(p)]
        right = [0.0] * p
        for i in range(p):
            for j in range(p):
                total = 0.0
                for k in range(n):
                    total += features[k][i] * features[k][j]
                gram[i][j] = total
            gram[i][i] += ridge
            total = 0.0
            for k in range(n):
                total += features[k][i] * ys[k]
            right[i] = total
        return solve(gram, right)
    gram = [[0.0] * n for _ in range(n)]
    for i in range(n):
        for j in range(n):
            total = 0.0
            for k in range(p):
                total += features[i][k] * features[j][k]
            gram[i][j] = total
        gram[i][i] += ridge
    a = solve(gram, list(ys))
    weights = []
    for k in range(p):
        total = 0.0
        for i in range(n):
            total += features[i][k] * a[i]
        weights.append(total)
    return weights


def predict(weights: list[float], x: float) -> float:
    basis = legendre(x, len(weights))
    total = 0.0
    for k in range(len(weights)):
        total += weights[k] * basis[k]
    return total


def mean_squared_error(weights: list[float], xs: list[float], ys: list[float]) -> float:
    total = 0.0
    for k in range(len(xs)):
        gap = predict(weights, xs[k]) - ys[k]
        total += gap * gap
    return total / len(xs)


def thousandths(x: float) -> int:
    """An error in thousandths, to the nearest whole one: small errors would otherwise print with an exponent."""
    return int(x * 1000.0 + 0.5)


def clamp(value: float, low: float, high: float) -> float:
    return low if value < low else high if value > high else value


def run(input: dict, t: Tracer) -> None:
    count = input["points"]
    noise = input["noise"]
    ridge = input["ridge"]
    sizes = input["sizes"]
    prng = Prng(input["seed"])
    # Training points evenly spaced, each a sample of the curve plus noise.
    xs = []
    ys = []
    for k in range(count):
        x = -0.95 + 1.9 * k / (count - 1) if count > 1 else 0.0
        bump = prng.next_gaussian()
        xs.append(x)
        ys.append(target(x) + noise * bump)
    # Test points: the curve itself, on a fine grid.
    grid = input["grid"]
    test_xs = [-1.0 + 2.0 * k / (grid - 1) for k in range(grid)]
    test_ys = [target(x) for x in test_xs]

    t.legend("done", "The true curve")
    t.legend("target", "The fitted curve")
    plane = t.plane("data", input["plane"])
    low = plane.y_min()
    high = plane.y_max()
    plane.path("truth", [(test_xs[k], test_ys[k]) for k in range(grid)], False, "done")
    for k in range(count):
        plane.add(xs[k], clamp(ys[k], low, high))
    chart = t.plot("error", ["test", "train"], "features", "mean squared error")
    t.set("training points", count)

    worst = 0
    worst_error = 0.0
    last_error = 0.0
    for index in range(len(sizes)):
        p = sizes[index]
        features = [legendre(x, p) for x in xs]
        weights = fit(features, ys, ridge)
        train_error = mean_squared_error(weights, xs, ys)
        test_error = mean_squared_error(weights, test_xs, test_ys)
        t.set("features", p)
        # A fit that leaves the picture is drawn along its edge.
        plane.path("fit", [(x, clamp(predict(weights, x), low, high)) for x in test_xs], False, "target")
        chart.add("train", p, train_error)
        chart.add("test", p, test_error)
        if p == count:
            if ridge > 1e-6:
                t.note(f"{p} features for {count} points: the fit could reach every point, but the ridge makes the weights that takes too costly")
            elif noise == 0.0:
                t.note(f"{p} features for {count} points: one fit passes through them all, and with no noise in the points it lies on the curve")
            else:
                t.note(f"{p} features for {count} points: the fit must pass through every noisy point, and only one fit can")
        if index == 0 or test_error > worst_error:
            worst = p
            worst_error = test_error
        last_error = test_error

    t.set("worst test error at features", worst)
    t.set("worst test error x 1000", thousandths(worst_error))
    t.set("last test error x 1000", thousandths(last_error))
    if worst_error > 10.0 * last_error and count - 2 <= worst <= count + 2:
        t.note(f"Test error peaks at {worst} features, where the model can only just fit the {count} points, and falls again beyond")
    else:
        t.note(f"No peak stands out near {count} features in this sweep")
