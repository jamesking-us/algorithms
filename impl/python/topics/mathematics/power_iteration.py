"""Power iteration: multiply a vector by a matrix again and again, rescaling it to length 1, and it turns towards
the direction the matrix stretches most: the eigenvector of the eigenvalue largest in size.

Write the start as a mix of eigenvectors. Each multiplication scales every part by its eigenvalue, so
after k steps the part along the dominant eigenvector has grown by its eigenvalue to the power k, more
than any other. The Rayleigh quotient v · Av of the unit vector v then estimates that eigenvalue.
"""

import math

from algoviz import TracedGrid, TracedPlane, TracedPlot, Tracer, fmath


def power_iteration(
    matrix: TracedGrid, vx: float, vy: float, tolerance: float, max_steps: int,
    plane: TracedPlane, chart: TracedPlot, t: Tracer,
) -> float | None:
    """Return the dominant eigenvalue of the 2×2 matrix, or None if the vector has not settled after max_steps.

    The vector has settled when a step turns it by less than tolerance (allowing it to flip, which a
    negative eigenvalue does at every step)."""
    a = matrix.get_real(0, 0)
    b = matrix.get_real(0, 1)
    c = matrix.get_real(1, 0)
    d = matrix.get_real(1, 1)
    length = math.sqrt(vx * vx + vy * vy)
    vx /= length
    vy /= length
    point = plane.add(vx, vy, label="v0")
    plane.path("vector v", [(0.0, 0.0), (vx, vy)], state="active")
    for step in range(1, max_steps + 1):
        wx = a * vx + b * vy
        wy = c * vx + d * vy
        plane.path("image A v", [(0.0, 0.0), (wx, wy)], state="frontier")
        rayleigh = vx * wx + vy * wy  # v · Av, with v of length 1
        chart.add("Rayleigh quotient", step, rayleigh)
        t.set("Rayleigh quotient", rayleigh)
        length = math.sqrt(wx * wx + wy * wy)
        if length == 0.0:
            t.note("A v is zero: v lies along an eigenvector whose eigenvalue is 0, and there is nothing to rescale")
            return None
        wx /= length
        wy /= length
        # How far v turned: the smaller of |w − v|² and |w + v|², so that a flip to −v counts as no turn.
        minus = (wx - vx) * (wx - vx) + (wy - vy) * (wy - vy)
        plus = (wx + vx) * (wx + vx) + (wy + vy) * (wy + vy)
        turned = min(minus, plus)
        vx, vy = wx, wy
        plane.mark(point, "visited")
        point = plane.add(vx, vy, label=f"v{step}")
        plane.path("vector v", [(0.0, 0.0), (vx, vy)], state="active")
        if turned <= tolerance * tolerance:
            plane.path("image A v", [])
            plane.mark(point, "path")
            return rayleigh
    t.note(f"After {max_steps} steps v is still turning: no single direction has taken over")
    return None


def unit_circle(segments: int) -> list[tuple[float, float]]:
    """Points around the circle of radius 1, where every rescaled vector ends."""
    circle = []
    for k in range(segments):
        angle = 2.0 * fmath.PI * k / segments
        circle.append((fmath.cos(angle), fmath.sin(angle)))
    return circle


def run(input: dict, t: Tracer) -> None:
    t.legend("active", "Vector v")
    t.legend("frontier", "Image A v")
    plane = t.plane("vectors", input["plane"])
    plane.path("unit circle", unit_circle(48), closed=True)
    matrix = t.grid("A", {"values": input["matrix"], "row_labels": ["1", "2"], "col_labels": ["1", "2"]})
    chart = t.plot("estimates", ["Rayleigh quotient", "dominant eigenvalue"], "step", "estimate")
    if "eigenvalue" in input:  # the answer, when known, drawn as a level line to compare against
        chart.add("dominant eigenvalue", 1, input["eigenvalue"])
        chart.add("dominant eigenvalue", input["max_steps"], input["eigenvalue"])
    start = input["start"]
    power_iteration(matrix, float(start[0]), float(start[1]), input["tolerance"], input["max_steps"], plane, chart, t)
