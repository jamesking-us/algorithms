from algoviz import Prng
from algoviz.generate import random_graph

from . import generator


def random_tree(prng: Prng, depth: int, spread: int):
    """Nested lists `depth` levels deep with one to three moves at every position."""
    if depth == 0:
        return prng.next_int(spread) - spread // 3
    return [random_tree(prng, depth - 1, spread) for _ in range(1 + prng.next_int(3))]


@generator("game-search/minimax", "game-search/alpha-beta-pruning")
def game_tree(prng: Prng) -> dict:
    """A small game tree. A narrow range of scores makes ties, which decide which move is reported."""
    depth = 1 + prng.next_int(4)
    spread = 4 if prng.next_int(3) == 0 else 40
    return {"depth": depth, "tree": random_tree(prng, depth, spread)}


@generator("game-search/constraint-satisfaction")
def map_and_colours(prng: Prng) -> dict:
    """A random map of up to eight regions with two to four colours, often too few."""
    borders = random_graph(prng, max_nodes=8)
    if prng.next_int(2) == 0:
        # More borders: dense maps are the ones that run into dead ends.
        present = {(min(u, v), max(u, v)) for u, v in borders["edges"]}
        regions = len(borders["nodes"])
        for u in range(regions):
            for v in range(u + 1, regions):
                if (u, v) not in present and prng.next_int(100) < 30:
                    borders["edges"].append([u, v])
    return {
        "colours": 2 + prng.next_int(3),
        "mrv": prng.next_int(2) == 1,
        "ac3": prng.next_int(2) == 1,
        "map": borders,
    }
