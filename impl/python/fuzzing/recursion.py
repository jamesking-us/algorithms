from algoviz import Prng

from . import generator
from .graphs import open_cell, random_map


@generator("recursion/flood-fill")
def map_and_start(prng: Prng) -> dict:
    grid = random_map(prng)
    return {"grid": grid, "start": open_cell(prng, grid["cells"])}


@generator("recursion/n-queens")
def board_size(prng: Prng) -> dict:
    return {"n": 1 + prng.next_int(6)}


def solved_sudoku(prng: Prng, box: int) -> list[list[int]]:
    """A valid filled grid: a fixed pattern with its digits, rows and columns shuffled within their bands."""
    n = box * box

    def shuffled_lines() -> list[int]:
        bands = list(range(box))
        prng.shuffle(bands)
        lines = []
        for band in bands:
            within = list(range(box))
            prng.shuffle(within)
            lines += [band * box + k for k in within]
        return lines

    rows, cols = shuffled_lines(), shuffled_lines()
    digits = list(range(1, n + 1))
    prng.shuffle(digits)
    return [[digits[(box * (r % box) + r // box + c) % n] for c in cols] for r in rows]


@generator("recursion/sudoku-solver")
def small_sudoku(prng: Prng) -> dict:
    """A 4x4 puzzle. One time in four a given is overwritten, which usually leaves no solution."""
    values = solved_sudoku(prng, 2)
    for row in values:
        for c in range(4):
            if prng.next_int(5) < 3:
                row[c] = 0
    if prng.next_int(4) == 0:
        values[prng.next_int(4)][prng.next_int(4)] = 1 + prng.next_int(4)
    return {"grid": {"values": values}}


@generator("recursion/permutations-and-subsets")
def few_distinct_values(prng: Prng) -> dict:
    values = list(range(1, 10))
    prng.shuffle(values)
    return {"values": values[: prng.next_int(5)]}


@generator("recursion/tower-of-hanoi")
def tower_height(prng: Prng) -> dict:
    """A tower of zero to seven discs."""
    return {"discs": prng.next_int(8)}


@generator("recursion/call-stack")
def factorial_or_sum(prng: Prng) -> dict:
    """A number for the factorial, a list for the sum, or both. 12! is the largest factorial that fits in 32 bits."""
    choice = prng.next_int(3)
    input = {}
    if choice != 1:
        input["n"] = prng.next_int(13)
    if choice != 0:
        input["values"] = [prng.next_int(41) - 20 for _ in range(prng.next_int(9))]
    return input


@generator("recursion/closest-pair-of-points")
def scattered_points(prng: Prng) -> dict:
    """0 to 20 points on a grid. On the coarse grids many share an x or are equally close; some coincide."""
    size = [3, 10, 30][prng.next_int(3)]
    step = [1, 1, 10][prng.next_int(3)]  # one time in three the coordinates are tenths
    points = []
    for _ in range(prng.next_int(21)):
        points.append([prng.next_int(size * step + 1) / step, prng.next_int(size * step + 1) / step])
    if prng.next_int(5) == 0:
        points = [[size / 2, y] for _, y in points]  # a vertical column: every point is in every strip
    return {"plane": {"x_min": 0, "x_max": size, "y_min": 0, "y_max": size}, "points": points}
