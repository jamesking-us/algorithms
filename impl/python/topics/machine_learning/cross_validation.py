"""k-fold cross-validation: estimate how well a model will do on new data, using only the data you have.

The points are dealt into k folds. Each fold in turn is held out: the model is fitted to the other k - 1 folds and
its error measured on the fold it never saw. The k errors are averaged. Here this chooses a polynomial's degree,
and the choice is then checked against points held back from the start. A second mode shows leakage: choosing
features with all the data before splitting it lets the held-out folds influence the model they are meant to test.
"""

from algoviz import Prng, TracedGrid, TracedPlane, TracedPlot, Tracer, fmath

RIDGE = 1e-6  # added to the diagonal so a fit with fewer points than coefficients still has one answer
CURVE = 41  # a fitted curve is drawn through this many points


def solve(matrix: list[list[float]], right: list[float]) -> list[float]:
    """Gaussian elimination with partial pivoting (the first of equal pivots wins)."""
    n = len(right)
    a = [list(row) + [right[r]] for r, row in enumerate(matrix)]
    for col in range(n):
        pivot = col
        for r in range(col + 1, n):
            if abs(a[r][col]) > abs(a[pivot][col]):
                pivot = r
        a[col], a[pivot] = a[pivot], a[col]
        for r in range(col + 1, n):
            factor = a[r][col] / a[col][col]
            for c in range(col, n + 1):
                a[r][c] -= factor * a[col][c]
    solution = [0.0] * n
    for r in range(n - 1, -1, -1):
        total = a[r][n]
        for c in range(r + 1, n):
            total -= a[r][c] * solution[c]
        solution[r] = total / a[r][r]
    return solution


def least_squares(rows: list[list[float]], targets: list[float]) -> list[float]:
    """The coefficients minimising the squared error, from the normal equations (XᵀX + ridge·I) w = Xᵀy."""
    size = len(rows[0])
    matrix = [[0.0] * size for _ in range(size)]
    right = [0.0] * size
    for k in range(len(rows)):
        for i in range(size):
            right[i] += rows[k][i] * targets[k]
            for j in range(size):
                matrix[i][j] += rows[k][i] * rows[k][j]
    for i in range(size):
        matrix[i][i] += RIDGE
    return solve(matrix, right)


def powers(x: float, degree: int) -> list[float]:
    row = [1.0]
    for _ in range(degree):
        row.append(row[-1] * x)
    return row


def evaluate(coefficients: list[float], x: float) -> float:
    """Horner's rule."""
    total = 0.0
    for k in range(len(coefficients) - 1, -1, -1):
        total = total * x + coefficients[k]
    return total


def square_error(coefficients: list[float], xs: list[float], ys: list[float], members: list[int]) -> float:
    total = 0.0
    for k in members:
        miss = evaluate(coefficients, xs[k]) - ys[k]
        total += miss * miss
    return total / len(members)


def fit(xs: list[float], ys: list[float], members: list[int], degree: int) -> list[float]:
    return least_squares([powers(xs[k], degree) for k in members], [ys[k] for k in members])


def deal(prng: Prng, count: int, folds: int) -> list[int]:
    """Shuffle the points, then deal them round the folds like cards: fold[k] is point k's fold."""
    order = list(range(count))
    prng.shuffle(order)
    fold = [0] * count
    for position in range(count):
        fold[order[position]] = position % folds
    return fold


def curve(coefficients: list[float], plane: TracedPlane) -> list[tuple[float, float]]:
    """The fitted polynomial across the plane, clipped to its height so a wild fit stays on the picture."""
    line = []
    for s in range(CURVE):
        x = plane.x_min() + (plane.x_max() - plane.x_min()) * s / (CURVE - 1)
        y = evaluate(coefficients, x)
        line.append((x, plane.y_min() if y < plane.y_min() else (plane.y_max() if y > plane.y_max() else y)))
    return line


def choose_degree(input: dict, t: Tracer) -> None:
    prng = Prng(input["seed"])
    count = input["points"]
    noise = input["noise"]
    xs = []
    ys = []
    for _ in range(count + input["test"]):
        x = prng.next_double() * 2.0 - 1.0
        xs.append(x)
        ys.append(fmath.sin(3.0 * x) + noise * prng.next_gaussian())
    training = list(range(count))
    test = list(range(count, count + input["test"]))
    folds = input["folds"]
    repeats = input["repeats"]
    degrees = input["degrees"]
    detailed = repeats == 1 and folds <= 5
    t.legend("active", "Held-out fold")
    t.legend("done", "Chosen degree")
    t.legend("target", "Lowest test error")

    plane = t.plane("data", input["plane"])
    dots = [plane.add(xs[k], ys[k]) for k in training]
    for k in test:
        plane.mark(plane.add(xs[k], ys[k], None, "diamond"), "visited")
    shuffles = []
    for r in range(repeats):
        shuffles.append(deal(prng, count, folds))
    for k in training:
        plane.group(dots[k], shuffles[0][k])
    table = t.table("errors", [f"degree {d}" for d in range(degrees + 1)], ["training", "validation", "test"])
    names = ["training", "test"] + [f"validation {r + 1}" if repeats > 1 else "validation" for r in range(repeats)]
    chart = t.plot("mean squared error", names, "degree", "mean squared error", log_y=True)
    t.set("folds", folds)

    validation = []
    test_errors = []
    for degree in range(degrees + 1):
        everything = fit(xs, ys, training, degree)
        plane.path("fit on all points", curve(everything, plane), False, "path")
        total = 0.0
        for r in range(repeats):
            fold_total = 0.0
            for f in range(folds):
                held = [k for k in training if shuffles[r][k] == f]
                kept = [k for k in training if shuffles[r][k] != f]
                coefficients = fit(xs, ys, kept, degree)
                error = square_error(coefficients, xs, ys, held)
                fold_total += error
                if detailed:
                    plane.mark_all([dots[k] for k in held], "active")
                    plane.path("fit without the fold", curve(coefficients, plane), False, "frontier")
                    t.set("fold error", error)
                    plane.mark_all([dots[k] for k in held], "idle")
            chart.add(names[2 + r], degree, fold_total / folds)
            total += fold_total / folds
        validation.append(total / repeats)
        test_errors.append(square_error(everything, xs, ys, test))
        training_error = square_error(everything, xs, ys, training)
        table.set_real(degree, 0, training_error)
        table.set_real(degree, 1, validation[degree])
        table.set_real(degree, 2, test_errors[degree])
        chart.add("training", degree, training_error)
        chart.add("test", degree, test_errors[degree])

    chosen = 0
    best = 0
    for degree in range(1, degrees + 1):
        if validation[degree] < validation[chosen]:
            chosen = degree
        if test_errors[degree] < test_errors[best]:
            best = degree
    table.mark(chosen, 1, "done")
    table.mark(best, 2, "target")
    plane.path("fit on all points", curve(fit(xs, ys, training, chosen), plane), False, "path")
    t.set("chosen degree", chosen)
    if chosen == best:
        t.note(f"Cross-validation picks degree {chosen}, which is also the degree with the lowest error on the {len(test)} held-back points")
    else:
        t.note(f"Cross-validation picks degree {chosen}; on the {len(test)} held-back points degree {best} would have done best")
    if folds == count:
        t.note("Leave-one-out: every model is fitted to all points but one, so the estimate is nearly free of the pessimism of smaller training sets, and no shuffle can change it")
    elif repeats > 1:
        t.note(f"With {folds} folds each model sees only {count - count // folds} of the {count} points, and each shuffle of the same points gives a different validation curve")


def correlation(xs: list[float], ys: list[float], members: list[int]) -> float:
    """Pearson's correlation over the listed rows."""
    mean_x = 0.0
    mean_y = 0.0
    for k in members:
        mean_x += xs[k]
        mean_y += ys[k]
    mean_x /= len(members)
    mean_y /= len(members)
    cross = 0.0
    square_x = 0.0
    square_y = 0.0
    for k in members:
        cross += (xs[k] - mean_x) * (ys[k] - mean_y)
        square_x += (xs[k] - mean_x) * (xs[k] - mean_x)
        square_y += (ys[k] - mean_y) * (ys[k] - mean_y)
    spread = square_root(square_x * square_y)
    return cross / spread if spread > 0.0 else 0.0


def square_root(x: float) -> float:
    """Newton's method for the square root: the same steps in every language."""
    if x <= 0.0:
        return 0.0
    guess = x if x > 1.0 else 1.0
    for _ in range(80):
        better = 0.5 * (guess + x / guess)
        if better >= guess:
            break
        guess = better
    return guess


def strongest(columns: list[list[float]], ys: list[float], members: list[int], count: int,
              table: TracedGrid, column: int) -> list[int]:
    """The `count` features most correlated with the target over these rows (by size; the first on a tie). Each
    feature's correlation is written into the table and the chosen ones are marked."""
    scores = []
    for j in range(len(columns)):
        r = correlation(columns[j], ys, members)
        table.set_real(j, column, r)
        scores.append(r * r)
    chosen = []
    for _ in range(count):
        best = -1
        for j in range(len(columns)):
            if j not in chosen and (best < 0 or scores[j] > scores[best]):
                best = j
        chosen.append(best)
        table.mark(best, column, "target")
    chosen.sort()
    return chosen


def regression_error(columns: list[list[float]], ys: list[float], chosen: list[int], fit_rows: list[int],
                     test_rows: list[int]) -> float:
    """Fit y = w0 + Σ w_j·feature_j on fit_rows by least squares; the mean squared error on test_rows."""
    rows = [[1.0] + [columns[j][k] for j in chosen] for k in fit_rows]
    weights = least_squares(rows, [ys[k] for k in fit_rows])
    total = 0.0
    for k in test_rows:
        guess = weights[0]
        for c in range(len(chosen)):
            guess += weights[c + 1] * columns[chosen[c]][k]
        total += (guess - ys[k]) * (guess - ys[k])
    return total / len(test_rows)


def leak(input: dict, t: Tracer) -> None:
    """Pure noise: no feature has anything to do with the target. Any skill an estimate reports is imagined."""
    prng = Prng(input["seed"])
    count = input["points"]
    total = count + input["test"]
    width = input["features"]
    columns = [[prng.next_gaussian() for _ in range(total)] for _ in range(width)]
    ys = [prng.next_gaussian() for _ in range(total)]
    training = list(range(count))
    test = list(range(count, total))
    folds = input["folds"]
    select = input["select"]
    fold = deal(prng, count, folds)
    t.legend("target", "Selected feature")
    t.legend("rejected", "Optimistic estimate")

    table = t.table("correlation with y", [f"x{j + 1}" for j in range(width)],
                    ["all points"] + [f"without fold {f + 1}" for f in range(folds)])
    estimates = t.table("estimates", ["leaky CV", "honest CV", "new points", "guess the mean"], ["mean squared error"])
    chart = t.plot("error per fold", ["leaky", "honest"], "fold", "mean squared error")
    t.note(f"{width} features of pure noise and a target of pure noise: no model can beat guessing the mean on new points")

    # Leaky: choose the features with every point, then cross-validate only the fitting.
    leaked = strongest(columns, ys, training, select, table, 0)
    t.note(f"Choose the {select} features most correlated with y over all {count} points, before any split")
    leaky_total = 0.0
    honest_total = 0.0
    for f in range(folds):
        held = [k for k in training if fold[k] == f]
        kept = [k for k in training if fold[k] != f]
        leaky = regression_error(columns, ys, leaked, kept, held)
        chart.add("leaky", f + 1, leaky)
        leaky_total += leaky
        # Honest: the choice of features is part of the model, so it is made again without the held-out fold.
        own = strongest(columns, ys, kept, select, table, f + 1)
        honest = regression_error(columns, ys, own, kept, held)
        chart.add("honest", f + 1, honest)
        honest_total += honest
    estimates.set_real(0, 0, leaky_total / folds)
    estimates.set_real(1, 0, honest_total / folds)
    fresh = regression_error(columns, ys, leaked, training, test)
    estimates.set_real(2, 0, fresh)
    mean = 0.0
    for k in training:
        mean += ys[k]
    mean /= count
    guess = 0.0
    for k in test:
        guess += (ys[k] - mean) * (ys[k] - mean)
    estimates.set_real(3, 0, guess / len(test))
    if leaky_total < honest_total:
        estimates.mark(0, 0, "rejected")
        t.note("The leaky estimate is lower than the honest one: the held-out folds helped choose the features, so they were never really held out")
    else:
        t.note("Here the leaky estimate happens not to be lower: the leak is a bias on average, not a guarantee in every draw")


def run(input: dict, t: Tracer) -> None:
    if input["mode"] == "selection":
        leak(input, t)
    else:
        choose_degree(input, t)
