"""Bayesian optimization: look for the highest point of a function that is expensive to evaluate. Fit a
Gaussian process to the points tried so far, which gives a mean and an uncertainty everywhere; evaluate
next where mean plus a multiple of the uncertainty is highest; repeat."""

from algoviz import TracedPlane, Tracer, fmath


def square_root(x: float) -> float:
    """Newton's method, written out so that every language computes the same digits: start above the
    root and step down until the steps stop getting smaller."""
    if x <= 0.0:
        return 0.0
    root = x if x > 1.0 else 1.0
    while True:
        closer = 0.5 * (root + x / root)
        if closer >= root:
            return root
        root = closer


def objective(bumps: list[list[float]], x: float) -> float:
    """The function being optimised: a sum of bell-shaped bumps, each given as centre, width and height."""
    total = 0.0
    for centre, width, height in bumps:
        z = (x - centre) / width
        total += height * fmath.exp(-z * z)
    return total


def kernel(a: float, b: float, length: float, signal: float) -> float:
    """How strongly the values at two points are expected to agree: signal^2 when they coincide, falling
    off with distance on the scale of `length`."""
    d = (a - b) / length
    return signal * signal * fmath.exp(-0.5 * d * d)


def cholesky(matrix: list[list[float]]) -> list[list[float]]:
    """The lower triangle L with L times its transpose equal to a symmetric positive definite matrix."""
    n = len(matrix)
    lower = [[0.0] * n for _ in range(n)]
    for i in range(n):
        for j in range(i + 1):
            total = matrix[i][j]
            for k in range(j):
                total -= lower[i][k] * lower[j][k]
            if i == j:
                lower[i][j] = square_root(total)
            else:
                lower[i][j] = total / lower[j][j]
    return lower


def solve_lower(lower: list[list[float]], b: list[float]) -> list[float]:
    """Solve L y = b from the top row down."""
    y = [0.0] * len(b)
    for i in range(len(b)):
        total = b[i]
        for k in range(i):
            total -= lower[i][k] * y[k]
        y[i] = total / lower[i][i]
    return y


def solve_upper(lower: list[list[float]], y: list[float]) -> list[float]:
    """Solve L^T x = y from the bottom row up."""
    n = len(y)
    x = [0.0] * n
    for i in range(n - 1, -1, -1):
        total = y[i]
        for k in range(i + 1, n):
            total -= lower[k][i] * x[k]
        x[i] = total / lower[i][i]
    return x


class Surrogate:
    """A Gaussian process fitted to the evaluations so far: a cheap stand-in for the expensive function
    that says, for any x, what the value probably is and how unsure that guess is."""

    def __init__(self, xs: list[float], ys: list[float], length: float, signal: float, jitter: float) -> None:
        self.xs = list(xs)
        self.length, self.signal = length, signal
        n = len(xs)
        matrix = [[kernel(xs[i], xs[j], length, signal) for j in range(n)] for i in range(n)]
        for i in range(n):
            matrix[i][i] += jitter  # keeps the matrix safely positive definite
        self.lower = cholesky(matrix)
        self.weights = solve_upper(self.lower, solve_lower(self.lower, ys))  # K^-1 y

    def predict(self, x: float) -> tuple[float, float]:
        """The mean and the standard deviation of the value at x, given the evaluations."""
        near = [kernel(x, other, self.length, self.signal) for other in self.xs]
        mean = 0.0
        for i in range(len(near)):
            mean += near[i] * self.weights[i]
        v = solve_lower(self.lower, near)
        variance = self.signal * self.signal
        for value in v:
            variance -= value * value
        return mean, square_root(variance)


def two_places(value: float) -> str:
    """A number to two decimal places."""
    hundredths = int(value * 100.0 + 0.5) if value >= 0.0 else int(-value * 100.0 + 0.5)
    sign = "-" if value < 0.0 and hundredths > 0 else ""
    return f"{sign}{hundredths // 100}.{hundredths // 10 % 10}{hundredths % 10}"


class Search:
    """The evaluations paid for so far, and the best of them."""

    def __init__(self, bumps: list[list[float]], candidates: list[float], plane: TracedPlane, t: Tracer) -> None:
        self.bumps = bumps
        self.candidates = candidates
        self.plane = plane
        self.t = t
        self.chart = t.plot("progress", ["best value found"], "evaluations", "value")
        self.tried = [False] * len(candidates)
        self.xs: list[float] = []
        self.ys: list[float] = []
        self.best_point = -1
        self.best_x = 0.0
        self.best_y = 0.0

    def evaluate(self, k: int) -> None:
        """Pay for one evaluation of the function, at candidate k."""
        value = objective(self.bumps, self.candidates[k])
        self.tried[k] = True
        self.xs.append(self.candidates[k])
        self.ys.append(value)
        point = self.plane.add(self.candidates[k], value)
        self.plane.probe(point)
        self.plane.mark(point, "done")
        if self.best_point == -1 or value > self.best_y:
            if self.best_point != -1:
                self.plane.mark(self.best_point, "done")
            self.plane.mark(point, "target")
            self.best_point, self.best_x, self.best_y = point, self.candidates[k], value
        self.t.set("evaluations", len(self.xs))
        self.chart.add("best value found", len(self.xs), self.best_y)


def optimize(bumps: list[list[float]], start_at: list[int], grid: int, evaluations: int, length: float,
             signal: float, jitter: float, exploration: float, plane: TracedPlane,
             t: Tracer) -> tuple[float, float, int]:
    """Evaluate the candidates in `start_at`, then choose each next one by the upper confidence bound,
    up to `evaluations` in all. Candidates are `grid` evenly spaced values of x across the plane.
    Returns the best x found, its value and the number of evaluations made."""
    candidates = [plane.x_min() + (plane.x_max() - plane.x_min()) * k / (grid - 1) for k in range(grid)]
    plane.path("hidden function", [(x, objective(bumps, x)) for x in candidates], False, "rejected")
    search = Search(bumps, candidates, plane, t)
    for k in start_at:
        search.evaluate(k)
    while len(search.xs) < evaluations and len(search.xs) < grid:
        surrogate = Surrogate(search.xs, search.ys, length, signal, jitter)
        mean_line = []
        upper_line = []
        lower_line = []
        choice = -1
        choice_bound = 0.0
        for k in range(grid):
            mean, deviation = surrogate.predict(candidates[k])
            bound = mean + exploration * deviation
            mean_line.append((candidates[k], mean))
            upper_line.append((candidates[k], bound))
            lower_line.append((candidates[k], mean - exploration * deviation))
            if not search.tried[k] and (choice == -1 or bound > choice_bound):
                choice = k
                choice_bound = bound
        plane.path("mean", mean_line, False, "path")
        plane.path("upper bound", upper_line, False, "visited")
        plane.path("lower bound", lower_line, False, "visited")
        search.evaluate(choice)
    return search.best_x, search.best_y, len(search.xs)


def run(input: dict, t: Tracer) -> None:
    t.legend("rejected", "Hidden function")
    t.legend("path", "Surrogate mean")
    t.legend("visited", "Mean plus and minus the weighted uncertainty")
    t.legend("done", "Evaluated")
    t.legend("target", "Best so far")
    plane = t.plane("search", input["plane"])
    bumps = input["bumps"]
    grid = input["grid"]
    best_x, best_y, used = optimize(bumps, input["start_at"], grid, input["evaluations"], input["length"],
                                    input["signal"], input["jitter"], input["exploration"], plane, t)
    # For the note only: the true best candidate, by evaluating all of them, which the search cannot afford.
    top_x = plane.x_min()
    top_y = objective(bumps, top_x)
    for k in range(1, grid):
        x = plane.x_min() + (plane.x_max() - plane.x_min()) * k / (grid - 1)
        if objective(bumps, x) > top_y:
            top_x = x
            top_y = objective(bumps, x)
    t.note(f"Best found in {used} evaluations: f({two_places(best_x)}) = {two_places(best_y)}. "
           f"The highest of all {grid} candidates is f({two_places(top_x)}) = {two_places(top_y)}")
