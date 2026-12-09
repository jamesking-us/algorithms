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


def grid_world(prng: Prng) -> dict:
    """A small walled map with a start, a goal and a pit on three different open cells."""
    rows, cols = 1 + prng.next_int(5), 3 + prng.next_int(5)
    cells = [["#" if prng.next_int(4) == 0 else "." for _ in range(cols)] for _ in range(rows)]
    places = list(range(rows * cols))
    prng.shuffle(places)
    start, goal, pit = ([place // cols, place % cols] for place in places[:3])
    for r, c in (start, goal, pit):
        cells[r][c] = "."
    return {"world": {"cells": ["".join(row) for row in cells]}, "start": start, "goal": goal, "pit": pit}


@generator("game-search/value-iteration")
def world_and_rewards(prng: Prng) -> dict:
    """A grid world with free, cheap, costly or even paid steps, with and without a discount."""
    world = grid_world(prng)
    world["step_reward"] = [0.0, -0.04, -0.3, 0.05][prng.next_int(4)]
    world["discount"] = [0.5, 0.9, 1.0][prng.next_int(3)]
    world["tolerance"] = 0.001
    world["max_sweeps"] = 3 + prng.next_int(20)
    return world


@generator("game-search/q-learning")
def world_and_learner(prng: Prng) -> dict:
    """A grid world and a learner that may be careful or hasty, curious or not, with few episodes or many."""
    world = grid_world(prng)
    world["step_reward"] = [0.0, -0.04, -0.3][prng.next_int(3)]
    world["discount"] = [0.5, 0.9, 1.0][prng.next_int(3)]
    world["learning_rate"] = [0.1, 0.5, 1.0][prng.next_int(3)]
    world["epsilon"] = [0.0, 0.1, 0.5, 1.0][prng.next_int(4)]
    world["episodes"] = 1 + prng.next_int(40)
    world["max_steps"] = 1 + prng.next_int(40)
    world["seed"] = prng.next_int(1000)
    return world


@generator("game-search/monte-carlo-tree-search")
def pile_and_budget(prng: Prng) -> dict:
    """A small game of Nim, searched briefly or at length, with a cautious or a reckless exploration bonus."""
    return {
        "stones": 1 + prng.next_int(8),
        "max_take": 1 + prng.next_int(4),
        "exploration": [0.0, 0.5, 1.4, 3.0][prng.next_int(4)],
        "iterations": 1 + prng.next_int(50),
        "shown": prng.next_int(5),
        "seed": prng.next_int(1000),
    }
