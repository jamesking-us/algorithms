"""Lagrange interpolation: the one polynomial of lowest degree through a set of points, built as a sum of basis polynomials.

The basis polynomial L_i is 1 at the i-th point's x and 0 at every other point's x. Scaled by y_i, it
passes through point i and vanishes at the others, so adding the scaled basis polynomials of all the
points gives a curve through every one of them.
"""

from algoviz import TracedPlane, Tracer, fmath


def basis(xs: list[float], i: int, x: float) -> float:
    """L_i(x): the product over every other node j of (x − x_j) / (x_i − x_j)."""
    product = 1.0
    for j in range(len(xs)):
        if j != i:
            product *= (x - xs[j]) / (xs[i] - xs[j])
    return product


def interpolate(xs: list[float], ys: list[float], samples: list[float], plane: TracedPlane, nodes: list[int]) -> list[float]:
    """Return the interpolating polynomial at each sample x, drawing it as the terms y_i · L_i are added."""
    total = [0.0] * len(samples)
    for i in range(len(xs)):
        plane.mark(nodes[i], "active")
        term = []
        for k in range(len(samples)):
            height = ys[i] * basis(xs, i, samples[k])
            term.append((samples[k], height))
            total[k] += height
        plane.path("newest term", term, state="frontier")
        plane.path("interpolant", [(samples[k], total[k]) for k in range(len(samples))], state="path")
        plane.mark(nodes[i], "done")
    plane.path("newest term", [])
    return total


def runge(x: float) -> float:
    """Runge's function 1 / (1 + 25x²): smooth, yet hard to interpolate at equally spaced points."""
    return 1.0 / (1.0 + 25.0 * x * x)


def run(input: dict, t: Tracer) -> None:
    t.legend("frontier", "The newest term")
    t.legend("path", "Interpolant")
    plane = t.plane("plane", input["plane"])
    xs: list[float] = []
    ys: list[float] = []
    if "points" in input:
        for x, y in input["points"]:
            xs.append(float(x))
            ys.append(float(y))
    else:
        # Samples of Runge's function at n nodes on [-1, 1], equally spaced or at Chebyshev points.
        n = input["nodes"]
        for k in range(n):
            if input["spacing"] == "chebyshev":
                x = -fmath.cos((2 * k + 1) * fmath.PI / (2 * n))  # crowded towards the ends
            else:
                x = -1.0 + 2.0 * k / (n - 1)
            xs.append(x)
            ys.append(runge(x))
    count = 80
    samples = [plane.x_min() + (plane.x_max() - plane.x_min()) * k / count for k in range(count + 1)]
    if "points" not in input:
        plane.path("Runge's function", [(x, runge(x)) for x in samples])
    nodes = [plane.add(xs[i], ys[i], label=f"P{i}") for i in range(len(xs))]
    curve = interpolate(xs, ys, samples, plane, nodes)
    t.set("degree", len(xs) - 1)
    if "points" not in input:
        worst = 0.0  # how far the interpolant strays from the function between -1 and 1
        for k in range(len(samples)):
            if -1.0 <= samples[k] <= 1.0:
                worst = max(worst, abs(curve[k] - runge(samples[k])))
        t.set("largest error", worst)
