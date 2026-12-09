"""LSTM: one long short-term memory cell unrolled over a short sequence, with its gates deciding what to forget, write and show.

At every step the cell reads the input x and its own previous output h, and computes four numbers, each
from its own weights: the forget gate f, the input gate i and the output gate o (sigmoids, between 0 and 1)
and a candidate value g (tanh, between -1 and 1). The memory c is then f * c + i * g: keep a fraction f of
what was there and write a fraction i of the candidate. The output is h = o * tanh(c). Because c is carried
forward by multiplication with f alone, it can hold a value unchanged for as long as f stays near 1.
"""

from algoviz import TracedGrid, TracedPlot, Tracer, fmath

GATES = ["forget", "input", "candidate", "output"]
ROWS = ["x", "forget f", "input i", "candidate g", "output o", "cell c", "hidden h"]


def gate(weights: TracedGrid, row: int, x: float, h: float) -> float:
    """The weighted sum for one gate: w_x * x + w_h * h + bias, with the weights read from row `row`."""
    w_x = weights.get_real(row, 0)
    w_h = weights.get_real(row, 1)
    bias = weights.get_real(row, 2)
    return w_x * x + w_h * h + bias


def step(weights: TracedGrid, table: TracedGrid, k: int, x: float, c: float, h: float) -> tuple[float, float]:
    """Step k of the sequence: from the input and the state before, the new cell state and output."""
    f = fmath.sigmoid(gate(weights, 0, x, h))
    table.set_real(1, k, f)
    i = fmath.sigmoid(gate(weights, 1, x, h))
    table.set_real(2, k, i)
    g = fmath.tanh(gate(weights, 2, x, h))
    table.set_real(3, k, g)
    o = fmath.sigmoid(gate(weights, 3, x, h))
    table.set_real(4, k, o)
    c = f * c + i * g  # keep part of the old memory, write part of the candidate
    table.set_real(5, k, c)
    h = o * fmath.tanh(c)  # show part of the memory
    table.set_real(6, k, h)
    return c, h


def run(input: dict, t: Tracer) -> None:
    weights = t.grid("weights", {"values": input["weights"], "row_labels": GATES, "col_labels": ["w_x", "w_h", "bias"]})
    # One column per step, and column 0 for the state before the first step. Row 0 holds the inputs.
    xs = input["sequence"]
    values = [[None] + [float(x) for x in xs]] + [[None] * (len(xs) + 1) for _ in range(len(ROWS) - 1)]
    table = t.grid("steps", {"values": values, "row_labels": ROWS, "col_labels": [str(k) for k in range(len(xs) + 1)]})
    chart = t.plot("state", ["cell c", "hidden h"], "step", "value")
    c = 0.0
    h = 0.0
    table.set_real(5, 0, c)
    table.set_real(6, 0, h)
    chart.add("cell c", 0, c)
    chart.add("hidden h", 0, h)
    for k in range(1, len(xs) + 1):
        x = table.get_real(0, k)
        c, h = step(weights, table, k, x, c, h)
        chart.add("cell c", k, c)
        chart.add("hidden h", k, h)
