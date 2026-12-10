"""Gated recurrent unit: one GRU cell unrolled over a short sequence, with two gates deciding what to keep and what to replace.

At every step the cell reads the input x and its previous state h, and computes three numbers, each from its
own weights: the reset gate r and the update gate z (sigmoids, between 0 and 1) and a candidate n (tanh,
between -1 and 1). The reset gate decides how much of the old state the candidate may see: n is computed
from x and r * h. The new state is z * h + (1 - z) * n: keep a fraction z of the old state and fill the rest
with the candidate. There is no separate memory as in an LSTM: the state h is both the memory and the output.
"""

from algoviz import TracedGrid, Tracer, fmath

GATES = ["reset", "update", "candidate"]
ROWS = ["x", "reset r", "update z", "r * h", "candidate n", "hidden h"]


def weighted_sum(weights: TracedGrid, row: int, x: float, h: float) -> float:
    """w_x * x + w_h * h + bias, with the weights read from row `row`."""
    w_x = weights.get_real(row, 0)
    w_h = weights.get_real(row, 1)
    bias = weights.get_real(row, 2)
    return w_x * x + w_h * h + bias


def step(weights: TracedGrid, table: TracedGrid, k: int, x: float, h: float) -> float:
    """Step k of the sequence: from the input and the state before, the new state."""
    r = fmath.sigmoid(weighted_sum(weights, 0, x, h))
    table.set_real(1, k, r)
    z = fmath.sigmoid(weighted_sum(weights, 1, x, h))
    table.set_real(2, k, z)
    seen = r * h  # the part of the old state the candidate is allowed to see
    table.set_real(3, k, seen)
    n = fmath.tanh(weighted_sum(weights, 2, x, seen))
    table.set_real(4, k, n)
    h = z * h + (1.0 - z) * n  # keep a fraction z of the old state, take the rest from the candidate
    table.set_real(5, k, h)
    return h


def run(input: dict, t: Tracer) -> None:
    weights = t.grid("weights", {"values": input["weights"], "row_labels": GATES, "col_labels": ["w_x", "w_h", "bias"]})
    # One column per step, and column 0 for the state before the first step. Row 0 holds the inputs.
    xs = input["sequence"]
    values = [[None] + [float(x) for x in xs]] + [[None] * (len(xs) + 1) for _ in range(len(ROWS) - 1)]
    table = t.grid("steps", {"values": values, "row_labels": ROWS, "col_labels": [str(k) for k in range(len(xs) + 1)]})
    chart = t.plot("state", ["hidden h", "update z"], "step", "value")
    h = 0.0
    table.set_real(5, 0, h)
    chart.add("hidden h", 0, h)
    for k in range(1, len(xs) + 1):
        x = table.get_real(0, k)
        h = step(weights, table, k, x, h)
        chart.add("hidden h", k, h)
        chart.add("update z", k, table.real_value(2, k))
