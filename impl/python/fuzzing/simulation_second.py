from algoviz import Prng

from . import generator


@generator("simulation/abelian-sandpile")
def sandpile_drops(prng: Prng) -> dict:
    """Piles from 1 by 1 (every toppling loses all four grains) up, empty or random, any mix of shown and skipped grains."""
    grains = prng.next_int(40)
    data = {"size": 1 + prng.next_int(7), "grains": grains, "drop": ["centre", "random"][prng.next_int(2)],
            "detailed": prng.next_int(grains + 2), "show_every": 1 + prng.next_int(6), "seed": prng.next_int(1_000_000)}
    if prng.next_int(2) == 0:
        data["start"] = "random"
    return data


def balanced_word(prng: Prng, symbols: str, length: int) -> str:
    """Random symbols, with any brackets properly nested."""
    word, depth = [], 0
    for _ in range(length):
        k = prng.next_int(len(symbols) + 2)
        if k == len(symbols):
            word.append("[")
            depth += 1
        elif k == len(symbols) + 1 and depth > 0:
            word.append("]")
            depth -= 1
        elif k < len(symbols):
            word.append(symbols[k])
    return "".join(word) + "]" * depth


@generator("simulation/l-system")
def l_system_rules(prng: Prng) -> dict:
    """A few random rules over F, G, X, + and -, with brackets, grown a few generations (empty words included)."""
    rules = [[symbol, balanced_word(prng, "FGX+-", prng.next_int(6))] for symbol in "FX" if prng.next_int(3) > 0]
    return {"axiom": balanced_word(prng, "FGX+-", prng.next_int(5)), "rules": rules,
            "angle": [90, 60, 25.7, 22.5][prng.next_int(4)], "heading": [0, 90][prng.next_int(2)],
            "generations": prng.next_int(4), "plane": {"x_min": -10, "x_max": 10, "y_min": -10, "y_max": 10}}


@generator("simulation/perlin-noise")
def noise_lattice(prng: Prng) -> dict:
    """One-dimensional noise with up to three octaves, smooth or not, or a small two-dimensional lattice."""
    if prng.next_int(2) == 0:
        return {"dimensions": 1, "cells": 1 + prng.next_int(6), "samples": [1, 2, 4, 5][prng.next_int(4)],
                "octaves": 1 + prng.next_int(3), "smooth": prng.next_int(2) == 0, "seed": prng.next_int(1_000_000)}
    return {"dimensions": 2, "cells": 1 + prng.next_int(4), "samples": 1 + prng.next_int(2),
            "seed": prng.next_int(1_000_000)}


@generator("simulation/poisson-disc-sampling")
def disc_plane(prng: Prng) -> dict:
    """Planes anywhere (negative corners too), from smaller than one disc to a few dozen points, with 1 to 10 tries."""
    x_min = prng.next_int(9) - 4
    y_min = prng.next_int(9) - 4
    return {"plane": {"x_min": x_min, "x_max": x_min + 1 + prng.next_int(8), "y_min": y_min,
                      "y_max": y_min + 1 + prng.next_int(8)},
            "radius": [0.75, 1, 1.5, 2, 2.5][prng.next_int(5)], "tries": 1 + prng.next_int(10),
            "seed": prng.next_int(1_000_000)}


@generator("simulation/wave-function-collapse")
def tile_rules(prng: Prng) -> dict:
    """Random symmetric rules over up to six tiles on small grids. One tile may always sit next to itself, so
    some filling exists and every attempt has a chance; other rules may force contradictions and restarts."""
    tiles = ["sea", "coast", "land", "forest", "mountain", "snow"][:1 + prng.next_int(6)]
    keeper = prng.next_int(len(tiles))
    neighbours = [[a, b] for i, a in enumerate(tiles) for b in tiles[i:]
                  if (a == b == tiles[keeper]) or prng.next_int(3) == 0]
    return {"tiles": tiles, "neighbours": neighbours, "weights": [1 + prng.next_int(4) for _ in tiles],
            "rows": 1 + prng.next_int(4), "cols": 1 + prng.next_int(5), "seed": prng.next_int(1_000_000)}


@generator("simulation/diffusion-limited-aggregation")
def walkers(prng: Prng) -> dict:
    """Small grids grown from the centre (at least 3 by 3, so the seed is off the edge) or from the bottom row,
    sticky or not, with up to two walkers shown step by step."""
    if prng.next_int(2) == 0:
        shape = {"rows": 3 + prng.next_int(7), "cols": 3 + prng.next_int(7), "seed": "centre"}
    else:
        shape = {"rows": 2 + prng.next_int(6), "cols": 1 + prng.next_int(9), "seed": "bottom"}
    return shape | {"particles": prng.next_int(16), "stickiness": [1.0, 0.5, 0.2][prng.next_int(3)],
                    "detailed": prng.next_int(3), "random": prng.next_int(1_000_000)}
