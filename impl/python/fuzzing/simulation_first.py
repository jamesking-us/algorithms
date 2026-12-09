from algoviz import Prng

from . import generator


def picture(prng: Prng, rows: int, cols: int, mark: str, percent: int) -> list[str]:
    """Rows of '.' with some cells, each with the given chance, drawn as `mark`."""
    return ["".join(mark if prng.next_int(100) < percent else "." for _ in range(cols)) for _ in range(rows)]


@generator("simulation/game-of-life")
def life_board(prng: Prng) -> dict:
    """Boards from 1 by 1 up, bounded or wrapped (tiny tori count one cell as several neighbours), drawn or random."""
    rows, cols = 1 + prng.next_int(7), 1 + prng.next_int(7)
    data = {"board": {"cells": picture(prng, rows, cols, "O", prng.next_int(60))},
            "wrap": prng.next_int(2) == 0, "generations": prng.next_int(10)}
    if prng.next_int(3) == 0:
        data["seed"] = prng.next_int(1_000_000)
        data["percent"] = prng.next_int(101)
    return data


@generator("simulation/elementary-cellular-automaton")
def automaton_rule(prng: Prng) -> dict:
    """Any of the 256 rules on short rows, with or without wrapping, shown in full or skipping ahead at once."""
    rows, cols = 1 + prng.next_int(7), 1 + prng.next_int(12)
    cells = picture(prng, 1, cols, "O", prng.next_int(60)) + ["." * cols] * (rows - 1)
    data = {"rule": prng.next_int(256), "wrap": prng.next_int(2) == 0, "detailed_rows": prng.next_int(rows + 1),
            "world": {"cells": cells}}
    if prng.next_int(3) == 0:
        data["seed"] = prng.next_int(1_000_000)
        data["percent"] = prng.next_int(101)
    return data


@generator("simulation/langtons-ant")
def ant_and_board(prng: Prng) -> dict:
    """Small boards with some black cells; the ant often walks off. Every mix of shown and skipped steps."""
    rows, cols = 1 + prng.next_int(8), 1 + prng.next_int(8)
    steps = prng.next_int(60)
    return {
        "board": {"cells": picture(prng, rows, cols, "B", prng.next_int(50))},
        "ant": [prng.next_int(rows), prng.next_int(cols)],
        "heading": ["up", "right", "down", "left"][prng.next_int(4)],
        "steps": steps,
        "detailed_steps": prng.next_int(steps + 2),
        "show_every": 1 + prng.next_int(7),
    }


@generator("simulation/percolation")
def percolation_grid(prng: Prng) -> dict:
    """Systems from 1 by 1 (one site touches both the top and the bottom) to 7 by 7."""
    n = 1 + prng.next_int(7)
    return {"grid": {"cells": ["=" * n] + ["." * n] * n + ["=" * n]}, "seed": prng.next_int(1_000_000)}


@generator("simulation/random-walk")
def walkers(prng: Prng) -> dict:
    """A few short walks, or a self-avoiding walk that may run out of steps before it is trapped."""
    self_avoiding = prng.next_int(2) == 0
    return {
        "plane": {"x_min": -6, "x_max": 6, "y_min": -6, "y_max": 6},
        "walkers": 1 if self_avoiding else 1 + prng.next_int(4),
        "steps": prng.next_int(40 if self_avoiding else 15),
        "self_avoiding": self_avoiding,
        "seed": prng.next_int(1_000_000),
    }


@generator("simulation/boids")
def small_flock(prng: Prng) -> dict:
    """A handful of boids in boxes of different shapes, any mix of the three rules, sometimes a predator."""
    width = 2.0 + prng.next_int(9)
    height = 2.0 + prng.next_int(9)
    data = {
        "plane": {"x_min": -1.0, "x_max": width - 1.0, "y_min": 0.0, "y_max": height},
        "boids": 1 + prng.next_int(6),
        "frames": prng.next_int(6),
        "speed": [0.0, 0.1, 0.3, 0.8][prng.next_int(4)],
        "sight": [0.5, 2.0, 3.0][prng.next_int(3)],
        "personal": [0.3, 0.8][prng.next_int(2)],
        "separation": [0.0, 0.2, 0.5][prng.next_int(3)],
        "alignment": [0.0, 0.3, 1.0][prng.next_int(3)],
        "cohesion": [0.0, 0.03, 0.2][prng.next_int(3)],
        "seed": prng.next_int(1_000_000),
    }
    if prng.next_int(3) == 0:
        data["predator"] = {"at": [prng.next_double() * (width - 1.0), prng.next_double() * height],
                            "velocity": [0.3 * prng.next_double(), -0.2 * prng.next_double()],
                            "fear": 2.0, "flee": 0.4}
    return data
