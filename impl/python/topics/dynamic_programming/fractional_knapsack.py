"""Fractional knapsack: fill a knapsack with the most value when items can be cut, by taking the best value per weight first."""

from functools import cmp_to_key

from algoviz import Tracer

WEIGHT, VALUE, TAKEN = 0, 1, 2  # the columns of the table


def name(k: int) -> str:
    """Items are named A, B, C, ... in input order."""
    return chr(ord("A") + k)


def fractional_knapsack(weights: list[int], values: list[int], capacity: int, t: Tracer) -> tuple[list[int], float]:
    """Return (taken, total): the weight taken of each item, and the value of what was taken.

    Weights are positive."""
    n = len(weights)

    def richer_first(i: int, j: int) -> int:
        # Negative when item i is worth more per unit of weight: values[i] / weights[i] > values[j] / weights[j].
        # Multiplying both sides by the two weights compares the same thing with nothing rounded.
        return values[j] * weights[i] - values[i] * weights[j]

    order = sorted(range(n), key=cmp_to_key(richer_first))  # best first; equal ratios stay in input order
    table = t.table("items", [name(k) for k in order], ["w", "v", "take"])
    for row in range(n):
        table.set(row, WEIGHT, weights[order[row]])
        table.set(row, VALUE, values[order[row]])

    taken = [0] * n
    total = 0.0
    room = capacity
    t.set("room", room)
    for row in range(n):
        k = order[row]
        weight = table.get(row, WEIGHT)
        take = min(weight, room)
        taken[k] = take
        table.set(row, TAKEN, take)
        if take == 0:
            table.mark(row, TAKEN, "rejected")  # the knapsack is already full
            continue
        table.mark(row, TAKEN, "path")
        if take < weight:
            t.note(f"Item {name(k)} does not fit whole: take {take} of its {weight}, and the same share of its value")
        total += values[k] * take / weight
        room -= take
        t.set("room", room)
        t.set("total value", total)
    return taken, total


def run(input: dict, t: Tracer) -> None:
    fractional_knapsack(input["weights"], input["values"], input["capacity"], t)
