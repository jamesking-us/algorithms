"""Self-organising map: a chain of units on the plane, each pulled towards the samples it wins and dragging its neighbours along.

The units are numbered along the chain. For each sample, the unit closest to it (the winner, or best
matching unit) moves part of the way towards it, and so do the units near the winner along the chain,
by less the further along they are. The neighbourhood and the step size both shrink as training goes on:
first the chain as a whole unfolds over the data, then each unit settles on its own patch.
"""

from algoviz import Prng, TracedPlane, Tracer, fmath


def winner(plane: TracedPlane, units: list[int], sample: int) -> int:
    """The index of the unit closest to the sample; the earliest one if several are equally close."""
    best = 0
    best_distance = 0.0
    for u in range(len(units)):
        dx = plane.x(units[u]) - plane.x(sample)
        dy = plane.y(units[u]) - plane.y(sample)
        distance = dx * dx + dy * dy  # squared: the order is the same and no square root is needed
        if u == 0 or distance < best_distance:
            best = u
            best_distance = distance
    return best


def chain(plane: TracedPlane, units: list[int]) -> list[tuple[float, float]]:
    return [(plane.x(unit), plane.y(unit)) for unit in units]


def train(plane: TracedPlane, t: Tracer, units: list[int], samples: list[int], steps: int,
          rate: list[float], width: list[float], prng: Prng) -> None:
    """Present `steps` random samples. Rate and neighbourhood width go from their first value to their second."""
    reach = -1
    for step in range(steps):
        progress = step / steps
        learning_rate = rate[0] + (rate[1] - rate[0]) * progress
        sigma = width[0] + (width[1] - width[0]) * progress
        # Units more than two widths along the chain from the winner are left alone.
        limit = 0
        while (limit + 1) * (limit + 1) <= 4.0 * sigma * sigma and limit + 1 < len(units):
            limit += 1
        if limit != reach:
            reach = limit
            t.set("neighbourhood", reach)

        sample = samples[prng.next_int(len(samples))]
        best = winner(plane, units, sample)
        plane.pair(sample, units[best])
        for u in range(max(0, best - reach), min(len(units), best + reach + 1)):
            d = u - best
            pull = learning_rate * fmath.exp(-(d * d) / (2.0 * sigma * sigma))
            x = plane.x(units[u])
            y = plane.y(units[u])
            plane.move(units[u], x + pull * (plane.x(sample) - x), y + pull * (plane.y(sample) - y))
        plane.path("chain", chain(plane, units))


def run(input: dict, t: Tracer) -> None:
    plane = t.plane("data", input["plane"])
    samples = []
    for x, y in input["samples"]:
        samples.append(plane.add(float(x), float(y)))
    prng = Prng(input["seed"])

    # The units start in a small random cluster in the middle of the plane.
    centre_x = (plane.x_min() + plane.x_max()) / 2.0
    centre_y = (plane.y_min() + plane.y_max()) / 2.0
    spread = (plane.x_max() - plane.x_min()) / 10.0
    units = []
    for u in range(input["units"]):
        x = centre_x + (prng.next_double() - 0.5) * spread
        y = centre_y + (prng.next_double() - 0.5) * spread
        unit = plane.add(x, y, str(u + 1), "diamond")
        plane.group(unit, 0)
        units.append(unit)
    plane.path("chain", chain(plane, units))
    train(plane, t, units, samples, input["steps"], input["rate"], input["width"], prng)
