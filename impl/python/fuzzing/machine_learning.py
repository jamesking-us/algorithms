from algoviz import Prng

from . import generator

UNIT_SQUARE = {"x_min": 0, "x_max": 1, "y_min": 0, "y_max": 1}


@generator("machine-learning/multilayer-perceptron")
def examples_and_settings(prng: Prng) -> dict:
    """A few labelled points and a short training run, with rates from gentle to violent."""
    examples = [
        [prng.next_int(11) / 10, prng.next_int(11) / 10, prng.next_int(2)] for _ in range(1 + prng.next_int(6))
    ]
    return {
        "plane": UNIT_SQUARE,
        "examples": examples,
        "hidden": 1 + prng.next_int(4),
        "epochs": prng.next_int(12),
        "rate": [0.05, 0.5, 5.0][prng.next_int(3)],
        "every": 1 + prng.next_int(4),
        "seed": prng.next_int(1_000_000),
    }
