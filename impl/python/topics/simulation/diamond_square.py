"""The diamond-square algorithm: a random landscape on a (2^k + 1) by (2^k + 1) grid of heights, coarse to fine.

Start with the four corners. Then, while the squares are bigger than one cell, halve them in two steps. The
diamond step sets the middle of every square to the average of its four corners plus a random offset. The square
step sets the middle of every edge to the average of the points above, right, below and left of it (three on the
border of the grid) plus a random offset. Every pass the offsets shrink by the roughness factor, so big hills come
first and small bumps last.
"""

from algoviz import Prng, TracedGrid, TracedPlane, Tracer

AROUND = ((-1, 0), (0, 1), (1, 0), (0, -1))  # above, right, below, left


def offset(amplitude: float, prng: Prng) -> float:
    """A random number between -amplitude and amplitude."""
    return (2.0 * prng.next_double() - 1.0) * amplitude


def diamond_step(heights: TracedGrid, h: list[list[float]], step: int, amplitude: float, prng: Prng) -> None:
    """The middle of every step-by-step square: the average of its corners plus an offset."""
    n = len(h)
    half = step // 2
    for r in range(half, n, step):
        for c in range(half, n, step):
            average = (h[r - half][c - half] + h[r - half][c + half] + h[r + half][c + half] + h[r + half][c - half]) / 4.0
            h[r][c] = average + offset(amplitude, prng)
            heights.set_real(r, c, h[r][c])
            heights.mark(r, c, "frontier")


def square_step(heights: TracedGrid, h: list[list[float]], step: int, amplitude: float, prng: Prng) -> None:
    """The middle of every edge: the average of the points half a step away that exist, plus an offset."""
    n = len(h)
    half = step // 2
    for r in range(0, n, half):
        for c in range((r + half) % step, n, step):
            total = 0.0
            count = 0
            for dr, dc in AROUND:
                nr, nc = r + dr * half, c + dc * half
                if 0 <= nr < n and 0 <= nc < n:
                    total += h[nr][nc]
                    count += 1
            h[r][c] = total / count + offset(amplitude, prng)
            heights.set_real(r, c, h[r][c])


def show_landscape(plane: TracedPlane, h: list[list[float]], step: int) -> None:
    """Draw the heights known so far, every `step`th row and column, as a landscape. Row 0 of the grid is the far
    edge of the plane."""
    n = len(h)
    points = (n - 1) // step + 1
    plane.set_field(points, points, lambda x, y: h[n - 1 - int(y)][int(x)], True)


def diamond_square(heights: TracedGrid, plane: TracedPlane, t: Tracer, h: list[list[float]], amplitude: float,
                   roughness: float, prng: Prng) -> None:
    """Fill in every height, pass by pass."""
    n = len(h)
    step = n - 1
    show_landscape(plane, h, step)
    while step > 1:
        t.set("step", step)
        t.set("offsets up to", amplitude)
        diamond_step(heights, h, step, amplitude, prng)
        square_step(heights, h, step, amplitude, prng)
        step //= 2
        amplitude *= roughness
        show_landscape(plane, h, step)


def run(input: dict, t: Tracer) -> None:
    t.legend("done", "Corner")
    t.legend("frontier", "Set by a diamond step")
    n = input["size"]
    prng = Prng(input["seed"])
    heights = t.table("heights", [str(r) for r in range(n)], [str(c) for c in range(n)])
    plane = t.plane("landscape", {"x_min": 0, "x_max": n - 1, "y_min": 0, "y_max": n - 1})
    h = [[0.0] * n for _ in range(n)]
    for (r, c), height in zip(((0, 0), (0, n - 1), (n - 1, n - 1), (n - 1, 0)), input["corners"]):
        h[r][c] = float(height)
        heights.set_real(r, c, h[r][c])
        heights.mark(r, c, "done")
    t.set("roughness", input["roughness"])
    diamond_square(heights, plane, t, h, input["amplitude"], input["roughness"], prng)
