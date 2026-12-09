"""Perlin noise: smooth random-looking values from random gradients fixed at the points of a lattice.

Each lattice point gets a random gradient: a slope in one dimension, a unit vector in two. The
noise at a point between lattice points blends what the gradients of the surrounding lattice
points predict for it, weighting them with the fade curve 6u^5 - 15u^4 + 10u^3, which is flat at
both ends so that the pieces join without kinks. The noise is 0 at every lattice point. Adding
octaves, copies at double the frequency and half the amplitude, gives finer detail.
"""

from algoviz import Prng, TracedGrid, TracedPlane, TracedPlot, Tracer, fmath

TAU = 6.283185307179586


def fade(u: float) -> float:
    """6u^5 - 15u^4 + 10u^3: 0 at 0 and 1 at 1, with zero slope and curvature at both ends."""
    return u * u * u * (u * (u * 6.0 - 15.0) + 10.0)


def noise_1d(gradients: list[float], x: float, smooth: bool) -> float:
    """Noise at x, from 0 to the number of cells: blend the lines through the two nearest lattice points."""
    i = min(int(x), len(gradients) - 2)
    u = x - i
    left = gradients[i] * u  # what the gradient at i predicts for x
    right = gradients[i + 1] * (u - 1.0)  # what the gradient at i + 1 predicts
    weight = fade(u) if smooth else u
    return left + weight * (right - left)


def noise_2d(gradients: list[list[tuple[float, float]]], x: float, y: float) -> float:
    """Noise at (x, y): each corner of the cell contributes its gradient's dot product with the offset to the point."""
    cells = len(gradients) - 1
    i = min(int(x), cells - 1)
    j = min(int(y), cells - 1)
    u = x - i
    v = y - j
    gx, gy = gradients[j][i]
    corner00 = gx * u + gy * v
    gx, gy = gradients[j][i + 1]
    corner10 = gx * (u - 1.0) + gy * v
    gx, gy = gradients[j + 1][i]
    corner01 = gx * u + gy * (v - 1.0)
    gx, gy = gradients[j + 1][i + 1]
    corner11 = gx * (u - 1.0) + gy * (v - 1.0)
    fu = fade(u)
    fv = fade(v)
    bottom = corner00 + fu * (corner10 - corner00)
    top = corner01 + fu * (corner11 - corner01)
    return bottom + fv * (top - bottom)


def perlin_1d(plane: TracedPlane, chart: TracedPlot | None, octaves: list[list[float]], samples: int,
              smooth: bool) -> list[float]:
    """Sample the sum of the octaves `samples` times per cell. Octave k has 2^k times as many cells and half the
    amplitude of octave k - 1. Returns the samples."""
    gradients = octaves[0]
    cells = len(gradients) - 1
    for i in range(cells + 1):
        plane.path(f"gradient {i}", [(i - 0.25, -0.25 * gradients[i]), (i + 0.25, 0.25 * gradients[i])], state="visited")
    values = []
    for s in range(cells * samples + 1):
        x = s / samples
        if s % samples == 0 and s < cells * samples:
            i = s // samples  # a new cell: show the two lines the noise blends across it
            plane.path("left line", [(i, 0.0), (i + 1.0, gradients[i])], state="frontier")
            plane.path("right line", [(i, -gradients[i + 1]), (i + 1.0, 0.0)], state="pivot")
        total = 0.0
        amplitude = 1.0
        frequency = 1.0
        for k in range(len(octaves)):
            value = amplitude * noise_1d(octaves[k], x * frequency, smooth)
            if chart is not None:
                chart.add(f"octave {k + 1}", x, value)
            total += value
            amplitude *= 0.5
            frequency *= 2.0
        plane.extend("noise", x, total)
        values.append(total)
    plane.path("left line", [])
    plane.path("right line", [])
    return values


def perlin_2d(plane: TracedPlane, table: TracedGrid, gradients: list[list[tuple[float, float]]], samples: int) -> None:
    """Fill the table with the noise at the centres of `samples` by `samples` squares in every cell, then colour the
    whole plane."""
    cells = len(gradients) - 1
    for j in range(cells + 1):
        for i in range(cells + 1):
            gx, gy = gradients[j][i]
            plane.add(i, j)
            plane.path(f"gradient {i},{j}", [(i, j), (i + 0.4 * gx, j + 0.4 * gy)], state="visited")
    n = cells * samples
    probe = plane.add(0.0, 0.0, "sample", "diamond")
    for r in range(n):
        y = (2 * (n - 1 - r) + 1) / (2 * samples)  # the table's top row is the top of the plane
        for c in range(n):
            x = (2 * c + 1) / (2 * samples)
            plane.move(probe, x, y)
            table.set_real(r, c, noise_2d(gradients, x, y))
    plane.remove(probe)
    plane.set_field(4 * cells + 1, 4 * cells + 1, lambda x, y: noise_2d(gradients, x, y))


def label(k: int, samples: int) -> str:
    """k / samples written out, 5 / 2 as "2.5" and 4 / 2 as "2". `samples` must divide 100."""
    whole = k // samples
    hundredths = k % samples * 100 // samples
    if hundredths == 0:
        return str(whole)
    return f"{whole}.{hundredths // 10}{hundredths % 10}".rstrip("0")


def run(input: dict, t: Tracer) -> None:
    t.legend("visited", "Gradient")
    t.legend("frontier", "Line of the left gradient")
    t.legend("pivot", "Line of the right gradient")
    prng = Prng(input["seed"])
    cells = input["cells"]
    samples = input["samples"]
    if input["dimensions"] == 1:
        plane = t.plane("noise", {"x_min": 0, "x_max": cells, "y_min": -1, "y_max": 1, "x_label": "x",
                                  "y_label": "noise"})
        octaves = []
        for k in range(input["octaves"]):
            octaves.append([2.0 * prng.next_double() - 1.0 for _ in range(cells * 2 ** k + 1)])
        chart = None
        if input["octaves"] > 1:
            chart = t.plot("octaves", [f"octave {k + 1}" for k in range(input["octaves"])], "x", "noise")
        perlin_1d(plane, chart, octaves, samples, input["smooth"])
    else:
        plane = t.plane("noise", {"x_min": 0, "x_max": cells, "y_min": 0, "y_max": cells})
        gradients = []
        for _ in range(cells + 1):
            row = []
            for _ in range(cells + 1):
                angle = TAU * prng.next_double()
                row.append((fmath.cos(angle), fmath.sin(angle)))
            gradients.append(row)
        n = cells * samples
        rows = [label(2 * (n - 1 - r) + 1, 2 * samples) for r in range(n)]
        cols = [label(2 * c + 1, 2 * samples) for c in range(n)]
        table = t.table("samples", rows, cols)
        perlin_2d(plane, table, gradients, samples)
