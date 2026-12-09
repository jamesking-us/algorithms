"""Hopfield network: store a few binary pictures in the weights between every pair of units, then recall one from a damaged copy.

Each unit is +1 or -1. Hebbian storage sets the weight between units i and j to the sum, over the stored
patterns, of x_i * x_j: units that agree in the patterns excite each other, units that disagree inhibit
each other. (Textbooks often divide by the number of units; that changes no sign, so no decision.) Recall updates one unit at a time, in a random order: the unit takes
the sign of its input, the weighted sum of all the others. Each such update can only lower the energy
E = -1/2 * sum of w_ij * s_i * s_j, so the state slides downhill until no unit wants to change.
"""

from algoviz import Prng, TracedGrid, TracedPlot, Tracer

STATE = {1: "frontier", -1: "visited"}  # on, off


def store(patterns: list[list[int]]) -> list[list[int]]:
    """Hebbian learning: w_ij is the sum over the patterns of x_i * x_j, and no unit connects to itself."""
    units = len(patterns[0])
    weights = [[0] * units for _ in range(units)]
    for i in range(units):
        for j in range(units):
            if i != j:
                total = 0
                for pattern in patterns:
                    total += pattern[i] * pattern[j]
                weights[i][j] = total
    return weights


def field(weights: list[list[int]], state: list[int], i: int) -> int:
    """The input to unit i: the weighted sum of every other unit's state."""
    total = 0
    for j in range(len(state)):
        total += weights[i][j] * state[j]
    return total


def energy(weights: list[list[int]], state: list[int]) -> int:
    """E = -1/2 * sum over i and j of w_ij * s_i * s_j. Stored patterns sit at the bottom of valleys."""
    total = 0
    for i in range(len(state)):
        total += state[i] * field(weights, state, i)
    return -total // 2  # the sum counts every pair twice, so it is even


def recall(weights: list[list[int]], state: list[int], picture: TracedGrid, chart: TracedPlot,
           t: Tracer, max_sweeps: int, prng: Prng) -> int:
    """Update units one at a time until a whole sweep changes nothing. Returns the number of sweeps made."""
    units = len(state)
    cols = picture.cols()
    updates = 0
    for sweep in range(1, max_sweeps + 1):
        t.set("sweep", sweep)
        order = list(range(units))
        prng.shuffle(order)  # asynchronous: a fresh random order every sweep
        flips = 0
        for i in order:
            picture.get(i // cols, i % cols)
            h = field(weights, state, i)
            wanted = state[i]
            if h > 0:
                wanted = 1
            elif h < 0:
                wanted = -1  # an input of exactly 0 leaves the unit as it is
            updates += 1
            if wanted != state[i]:
                state[i] = wanted
                picture.mark(i // cols, i % cols, STATE[wanted])
                flips += 1
                chart.add("energy", updates, energy(weights, state))
        t.set("flips", flips)
        if flips == 0:
            t.note("A whole sweep changed nothing: the state is a minimum of the energy")
            return sweep
    return max_sweeps


def to_units(rows: list[str]) -> list[int]:
    """A picture of '#' (on, +1) and '.' (off, -1), read row by row."""
    return [1 if ch == "#" else -1 for row in rows for ch in row]


def run(input: dict, t: Tracer) -> None:
    t.legend("frontier", "On (+1)")
    t.legend("visited", "Off (-1)")
    patterns = [to_units(rows) for rows in input["patterns"]]
    rows = len(input["start"])
    cols = len(input["start"][0])
    blank = {"cells": ["." * cols] * rows}
    for p in range(len(patterns)):
        shown = t.grid("pattern " + str(p + 1), blank)
        for i in range(rows * cols):
            if patterns[p][i] == 1:
                shown.mark(i // cols, i % cols, STATE[1])
    weights = store(patterns)
    t.note(f"Stored {len(patterns)} patterns: each weight is the sum of x_i * x_j over them")

    state = to_units(input["start"])
    picture = t.grid("state", blank)
    for i in range(rows * cols):
        picture.mark(i // cols, i % cols, STATE[state[i]])
    chart = t.plot("energy", ["energy"], "update", "energy")
    chart.add("energy", 0, energy(weights, state))
    recall(weights, state, picture, chart, t, input["max_sweeps"], Prng(input["seed"]))

    # Which stored pattern, if any, came back? A pattern's negative is a minimum too.
    for p in range(len(patterns)):
        overlap = 0
        for i in range(len(state)):
            overlap += state[i] * patterns[p][i]
        t.set("overlap " + str(p + 1), overlap)
        if overlap == len(state):
            t.note(f"Recalled pattern {p + 1} exactly")
        elif overlap == -len(state):
            t.note(f"Recalled the negative of pattern {p + 1}: flipping every unit leaves the energy unchanged")
