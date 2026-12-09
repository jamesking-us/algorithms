"""Box-Muller transform: turn two independent uniform random numbers into two independent normal ones.

Read the uniform pair (u1, u2) as a point in polar form: the angle is 2π·u2, a uniform direction, and
the radius is sqrt(−2 ln u1). That radius makes the squared distance from the origin exponentially
distributed, which is exactly how far a pair of independent standard normal numbers lies from (0, 0).
"""

import math

from algoviz import Prng, TracedArray, TracedPlane, Tracer, fmath

LOWEST = -3.0  # the histogram counts samples from -3 to 3 in bins of width 0.5
WIDTH = 0.5


def box_muller(u1: float, u2: float) -> tuple[float, float]:
    """Two independent standard normal numbers from two uniform ones, u1 in (0, 1] and u2 in [0, 1)."""
    radius = math.sqrt(-2.0 * fmath.log(u1))
    angle = 2.0 * fmath.PI * u2
    return radius * fmath.cos(angle), radius * fmath.sin(angle)


def count(histogram: TracedArray, z: float) -> bool:
    """Add z to its bin. Return False if it lies outside the bins."""
    position = math.floor((z - LOWEST) / WIDTH)
    if position < 0 or position >= histogram.size():
        return False
    histogram.set(position, histogram.peek(position) + 1)
    return True


def sample(pairs: int, prng: Prng, uniform: TracedPlane, normal: TracedPlane, histogram: TracedArray, t: Tracer) -> list[float]:
    """Draw `pairs` uniform pairs, transform each and count the results. Return the normal numbers in order."""
    values = []
    outside = 0
    for _ in range(pairs):
        u1 = 1.0 - prng.next_double()  # next_double is in [0, 1); log needs u1 > 0
        u2 = prng.next_double()
        quarter = math.floor(u2 * 4.0)  # which quarter turn the angle falls in, shown as a colour on both planes
        before = uniform.add(u1, u2)
        uniform.group(before, quarter)
        z0, z1 = box_muller(u1, u2)
        after = normal.add(z0, z1)
        normal.group(after, quarter)
        for z in (z0, z1):
            values.append(z)
            if not count(histogram, z):
                outside += 1
    total = 0.0
    for z in values:
        total += z
    mean = total / len(values)
    spread = 0.0
    for z in values:
        spread += (z - mean) * (z - mean)
    t.set("samples", len(values))
    t.set("mean", mean)
    t.set("variance", spread / len(values))
    t.set("outside the bins", outside)
    return values


def run(input: dict, t: Tracer) -> None:
    uniform = t.plane("uniform pairs", {"x_min": 0, "x_max": 1, "y_min": 0, "y_max": 1, "x_label": "u1", "y_label": "u2"})
    normal = t.plane("normal pairs", {"x_min": -3.5, "x_max": 3.5, "y_min": -3.5, "y_max": 3.5, "x_label": "z0", "y_label": "z1"})
    histogram = t.array("histogram", [0] * 12)
    sample(input["pairs"], Prng(input["seed"]), uniform, normal, histogram, t)
