"""Singular value decomposition of a small grey image, and compression by keeping its first k layers.

Any m-by-n matrix A is a sum of rank-one layers sigma * u * v^T, with orthonormal columns u, orthonormal
rows v and sigma >= 0 in decreasing order. Find them one at a time: power iteration on A^T A gives the
row pattern v of the strongest layer, A v gives sigma * u, and subtracting the layer (deflation) leaves a
residual whose strongest layer is the next one. Keeping the first k layers stores k * (m + n + 1)
numbers instead of m * n, and the error is exactly what the residual still holds.
"""

from algoviz import Prng, TracedGrid, TracedPlane, Tracer

MAX_STEPS = 500  # power iteration steps allowed per layer
SETTLED = 1e-12  # a step that moves the unit vector v by less than this (squared) ends the iteration
EMPTY = 1e-20  # a residual holding less than this share of the image's energy is treated as zero
SHOWN = (1, 2, 4, 8)  # the ranks whose storage and error are spelled out
SHARP = 3  # field samples along each side of a pixel, so that pixels show as blocks


def square_root(x: float) -> float:
    """Newton's method from above: each step lands nearer the root, until it stops getting smaller."""
    if x <= 0.0:
        return 0.0
    r = x if x > 1.0 else 1.0
    while True:
        nxt = 0.5 * (r + x / r)
        if nxt >= r:
            return r
        r = nxt


def decimal(value: float) -> str:
    """The number to one decimal place, written the same way in every language."""
    tenths = int(value * 10.0 + 0.5)
    return str(tenths // 10) + "." + str(tenths % 10)


def energy(a: list[list[float]]) -> float:
    """The sum of the squares of all entries (the squared Frobenius norm), in reading order."""
    total = 0.0
    for row in a:
        for x in row:
            total += x * x
    return total


def top_layer(a: list[list[float]], v: list[float]) -> tuple[float, list[float], list[float], int]:
    """Power iteration on A^T A from the unit vector v. Returns sigma, u, v and the number of steps taken."""
    m, n = len(a), len(a[0])
    steps = 0
    while steps < MAX_STEPS:
        steps += 1
        w = [0.0] * m  # w = A v
        for i in range(m):
            for j in range(n):
                w[i] += a[i][j] * v[j]
        z = [0.0] * n  # z = A^T w = A^T A v
        for j in range(n):
            for i in range(m):
                z[j] += a[i][j] * w[i]
        length = square_root(sum_of_squares(z))
        if length == 0.0:
            break
        moved = 0.0
        for j in range(n):
            z[j] /= length
            moved += (z[j] - v[j]) * (z[j] - v[j])
        v = z
        if moved <= SETTLED:
            break
    u = [0.0] * m  # u = A v / sigma
    for i in range(m):
        for j in range(n):
            u[i] += a[i][j] * v[j]
    sigma = square_root(sum_of_squares(u))
    if sigma > 0.0:
        u = [x / sigma for x in u]
    return sigma, u, v, steps


def sum_of_squares(x: list[float]) -> float:
    total = 0.0
    for value in x:
        total += value * value
    return total


def hundredths(value: float) -> float:
    """The value rounded to two decimal places, for display."""
    steps = int(abs(value) * 100.0 + 0.5)
    if steps == 0:
        return 0.0
    return -steps / 100.0 if value < 0.0 else steps / 100.0


def show(plane: TracedPlane, a: list[list[float]], lo: float, hi: float) -> None:
    """Colour the plane with the matrix, row 0 along the top, each entry a square block."""
    m, n = len(a), len(a[0])
    plane.set_field(SHARP * n, SHARP * m,
                    lambda x, y: hundredths(a[m - 1 - min(m - 1, int(y + 0.5))][min(n - 1, int(x + 0.5))]), lo=lo, hi=hi)


def svd_compression(image: list[list[float]], ranks: int, prng: Prng, sum_view: TracedPlane,
                    residual_view: TracedPlane, table: TracedGrid, t: Tracer) -> list[float]:
    """Peel off up to `ranks` layers, showing each, and return their singular values."""
    m, n = len(image), len(image[0])
    residual = [row[:] for row in image]
    approx = [[0.0] * n for _ in range(m)]
    total = energy(image)
    brightest = max(max(row) for row in image)
    sigmas = []
    for k in range(1, ranks + 1):
        start = [2.0 * prng.next_double() - 1.0 for _ in range(n)]
        length = square_root(sum_of_squares(start))
        sigma, u, v, steps = top_layer(residual, [x / length for x in start])
        sigmas.append(sigma)
        for i in range(m):
            for j in range(n):
                layer = sigma * u[i] * v[j]
                residual[i][j] -= layer
                approx[i][j] += layer
        show(sum_view, approx, 0.0, brightest)
        show(residual_view, residual, -brightest / 4.0, brightest / 4.0)
        left = energy(residual)
        done = left <= EMPTY * total  # nothing left but rounding error
        error = 0.0 if done else 100.0 * square_root(left / total)
        numbers = k * (m + n + 1)
        row = table.add_row(str(k))
        table.set_real(row, 0, sigma)
        table.set(row, 1, steps)
        table.set_real(row, 2, error)
        table.set(row, 3, numbers)
        t.set("rank", k)
        if k in SHOWN:
            t.note(f"Rank {k}: {numbers} numbers instead of {m * n}, error {decimal(error)}%")
        if done:
            t.note(f"Nothing is left: the image has rank {k}, and {k} layers rebuild it exactly")
            break
    return sigmas


def run(input: dict, t: Tracer) -> None:
    prng = Prng(input["seed"])
    if "image" in input:
        image = [[float(x) for x in row] for row in input["image"]]
    else:  # random grey levels
        levels = input["levels"]
        image = [[float(prng.next_int(levels)) for _ in range(input["width"])] for _ in range(input["height"])]
    m, n = len(image), len(image[0])
    spec = {"x_min": -0.5, "x_max": n - 0.5, "y_min": -0.5, "y_max": m - 0.5}
    original = t.plane("image", spec)
    sum_view = t.plane("sum of layers", spec)
    residual_view = t.plane("residual", spec)
    table = t.table("layers", [], ["sigma", "steps", "error %", "numbers"])
    brightest = max(max(row) for row in image)
    if brightest == 0.0:
        t.note("The image is black all over: there is nothing to compress")
        return
    show(original, image, 0.0, brightest)
    t.note(f"The image: {m} rows of {n} grey levels, {m * n} numbers")
    svd_compression(image, input["ranks"], prng, sum_view, residual_view, table, t)
