"""Generators for the searching techniques: jump and Fibonacci search, searching on the answer,
cycle finding, majority vote, three-way partition, prefix sums, saddleback search and meet in the middle."""

from algoviz import Prng

from . import generator


def sorted_values(prng: Prng, max_size: int) -> list[int]:
    size = prng.next_int(max_size + 1)
    return sorted(prng.next_int(100) for _ in range(size))


def target_for(prng: Prng, values: list[int]) -> int:
    """Half the time a value that is present; otherwise anything, including out of range."""
    if values and prng.next_int(2) == 0:
        return values[prng.next_int(len(values))]
    return prng.next_int(110) - 5


@generator("searching/jump-search", "searching/fibonacci-search")
def sorted_values_and_target(prng: Prng) -> dict:
    values = sorted_values(prng, 40)
    return {"values": values, "target": target_for(prng, values)}


@generator("searching/binary-search-the-answer")
def weights_and_days(prng: Prng) -> dict:
    weights = [1 + prng.next_int(20) for _ in range(1 + prng.next_int(14))]
    return {"weights": weights, "days": 1 + prng.next_int(len(weights) + 1)}


@generator("searching/floyd-cycle-finding")
def list_with_cycle(prng: Prng) -> dict:
    values = [prng.next_int(100) for _ in range(prng.next_int(16))]
    cycle_start = -1
    if values and prng.next_int(4) != 0:
        cycle_start = prng.next_int(len(values))
    return {"values": values, "cycle_start": cycle_start}


@generator("searching/boyer-moore-majority-vote")
def votes(prng: Prng) -> dict:
    size = prng.next_int(20)
    if prng.next_int(2) == 0:  # often a majority, to exercise both outcomes
        winner = prng.next_int(6)
        values = [winner if prng.next_int(3) != 0 else prng.next_int(6) for _ in range(size)]
    else:
        values = [prng.next_int(1 + prng.next_int(6)) for _ in range(size)]
    return {"values": values}


@generator("searching/dutch-national-flag")
def zeros_ones_twos(prng: Prng) -> dict:
    kinds = 1 + prng.next_int(3)
    return {"values": [prng.next_int(kinds) * (2 if kinds == 2 else 1) for _ in range(prng.next_int(20))]}


@generator("searching/prefix-sums")
def sums_and_queries(prng: Prng) -> dict:
    if prng.next_int(3) == 0:
        rows, cols = 1 + prng.next_int(5), 1 + prng.next_int(6)
        table = [[prng.next_int(20) - 5 for _ in range(cols)] for _ in range(rows)]
        rectangles = []
        for _ in range(prng.next_int(4)):
            r1 = prng.next_int(rows)
            r2 = r1 + prng.next_int(rows - r1)
            c1 = prng.next_int(cols)
            c2 = c1 + prng.next_int(cols - c1)
            rectangles.append([r1, c1, r2, c2])
        return {"table": {"values": table}, "rectangles": rectangles}
    n = 1 + prng.next_int(14)
    values = [prng.next_int(30) - 10 for _ in range(n)]
    queries, updates = [], []
    for _ in range(prng.next_int(5)):
        lo = prng.next_int(n)
        queries.append([lo, lo + prng.next_int(n - lo)])
    for _ in range(prng.next_int(5)):
        lo = prng.next_int(n)
        updates.append([lo, lo + prng.next_int(n - lo), prng.next_int(11) - 5])
    return {"values": values, "queries": queries, "updates": updates}


@generator("searching/saddleback-search")
def sorted_matrix_and_target(prng: Prng) -> dict:
    """Each cell exceeds the larger of its upper and left neighbours by 0 to 4."""
    rows, cols = 1 + prng.next_int(6), 1 + prng.next_int(7)
    matrix = [[0] * cols for _ in range(rows)]
    for r in range(rows):
        for c in range(cols):
            above = matrix[r - 1][c] if r > 0 else 0
            left = matrix[r][c - 1] if c > 0 else 0
            matrix[r][c] = max(above, left) + prng.next_int(5)
    flat = [value for row in matrix for value in row]
    return {"matrix": {"values": matrix}, "target": target_for(prng, flat)}


@generator("searching/meet-in-the-middle")
def values_and_subset_target(prng: Prng) -> dict:
    values = [1 + prng.next_int(30) for _ in range(prng.next_int(11))]
    if values and prng.next_int(2) == 0:  # the sum of a random subset
        target = sum(value for value in values if prng.next_int(2) == 0)
    else:
        target = prng.next_int(1 + sum(values) + 5)
    return {"values": values, "target": target}
