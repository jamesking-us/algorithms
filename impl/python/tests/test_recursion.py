"""Recursion and backtracking topics checked against brute force or the defining property of the result."""

from itertools import combinations, permutations, product

from hypothesis import assume, given, settings
from hypothesis import strategies as st

from algoviz import Prng, Tracer
from fuzzing.recursion import map_and_start, solved_sudoku
from topics.recursion import flood_fill, n_queens, permutations_and_subsets, sudoku_solver

# -- flood fill ------------------------------------------------------------------------


def reference_region(cells: list[str], start: list[int]) -> set[tuple[int, int]]:
    """Cells connected to start, by growing a set until a whole pass adds nothing. No recursion, no stack."""
    rows, cols = len(cells), len(cells[0])
    region = {(start[0], start[1])}
    grew = True
    while grew:
        grew = False
        for r in range(rows):
            for c in range(cols):
                if cells[r][c] == "#" or (r, c) in region:
                    continue
                if {(r - 1, c), (r, c + 1), (r + 1, c), (r, c - 1)} & region:
                    region.add((r, c))
                    grew = True
    return region


@given(seed=st.integers(0, 2**32))
def test_flood_fill_paints_exactly_the_connected_region(seed):
    input = map_and_start(Prng(seed))
    t = Tracer.none()
    grid = t.grid("grid", input["grid"])
    order = flood_fill.flood_fill(grid, t, grid.cell(*input["start"]))
    assert order[0] == grid.cell(*input["start"])
    assert len(order) == len(set(order))  # nothing is painted twice
    assert {(grid.row(cell), grid.col(cell)) for cell in order} == reference_region(input["grid"]["cells"], input["start"])


# -- n-queens --------------------------------------------------------------------------


def is_peaceful(queens: tuple[int, ...]) -> bool:
    """No two queens share a column or a diagonal (they cannot share a row: one per row)."""
    return all(
        queens[a] != queens[b] and abs(queens[a] - queens[b]) != b - a for a, b in combinations(range(len(queens)), 2)
    )


@settings(deadline=None, max_examples=16)
@given(n=st.integers(1, 8))
def test_n_queens_finds_the_first_solution(n):
    """Trying columns left to right, row by row, must find the lexicographically smallest solution."""
    answer = n_queens.n_queens(n, Tracer.none())
    expected = next((list(p) for p in permutations(range(n)) if is_peaceful(p)), [])
    assert answer == expected


# -- sudoku ----------------------------------------------------------------------------


def all_small_sudokus() -> list[tuple[tuple[int, ...], ...]]:
    """Every valid filled 4x4 grid, by brute force over all ways to choose four rows."""
    rows = list(permutations(range(1, 5)))
    found = []
    for grid in product(rows, repeat=4):
        columns_ok = all(len({grid[r][c] for r in range(4)}) == 4 for c in range(4))
        boxes_ok = all(
            len({grid[r][c] for r in (top, top + 1) for c in (left, left + 1)}) == 4
            for top in (0, 2)
            for left in (0, 2)
        )
        if columns_ok and boxes_ok:
            found.append(grid)
    return found


SMALL_SUDOKUS = all_small_sudokus()


def givens_conflict(values: list[list[int]]) -> bool:
    """Do two equal given digits share a row, a column or a box?"""
    n = len(values)
    box = 2 if n == 4 else 3
    given_cells = [(r, c) for r in range(n) for c in range(n) if values[r][c] != 0]
    for (r1, c1), (r2, c2) in combinations(given_cells, 2):
        same_box = r1 // box == r2 // box and c1 // box == c2 // box
        if values[r1][c1] == values[r2][c2] and (r1 == r2 or c1 == c2 or same_box):
            return True
    return False


def test_there_are_288_small_sudokus():
    assert len(SMALL_SUDOKUS) == 288


@given(
    solution=st.sampled_from(SMALL_SUDOKUS),
    blank=st.lists(st.booleans(), min_size=16, max_size=16),
    change=st.none() | st.tuples(st.integers(0, 3), st.integers(0, 3), st.integers(1, 4)),
)
def test_sudoku_4x4_against_every_valid_grid(solution, blank, change):
    values = [[0 if blank[4 * r + c] else solution[r][c] for c in range(4)] for r in range(4)]
    if change is not None:
        values[change[0]][change[1]] = change[2]  # may leave the puzzle without a solution
    assume(not givens_conflict(values))
    matching = [
        grid for grid in SMALL_SUDOKUS if all(values[r][c] in (0, grid[r][c]) for r in range(4) for c in range(4))
    ]

    t = Tracer.none()
    grid = t.grid("grid", {"values": [row[:] for row in values]})
    solved = sudoku_solver.solve_sudoku(grid, t)
    result = tuple(tuple(grid.value(r, c) for c in range(4)) for r in range(4))
    assert solved == bool(matching)
    if solved:
        assert result in matching  # valid, and every given is still in place
    else:
        assert result == tuple(tuple(row) for row in values)  # every attempt was undone


@settings(deadline=None, max_examples=25)
@given(seed=st.integers(0, 2**32), blanks=st.integers(30, 45))
def test_sudoku_9x9_solutions_are_valid(seed, blanks):
    prng = Prng(seed)
    values = solved_sudoku(prng, 3)
    cells = [(r, c) for r in range(9) for c in range(9)]
    prng.shuffle(cells)
    for r, c in cells[:blanks]:
        values[r][c] = 0

    t = Tracer.none()
    grid = t.grid("grid", {"values": [row[:] for row in values]})
    assert sudoku_solver.solve_sudoku(grid, t)
    result = [[grid.value(r, c) for c in range(9)] for r in range(9)]
    digits = set(range(1, 10))
    for k in range(9):
        assert set(result[k]) == digits
        assert {result[r][k] for r in range(9)} == digits
        top, left = 3 * (k // 3), 3 * (k % 3)
        assert {result[top + r][left + c] for r in range(3) for c in range(3)} == digits
    assert all(values[r][c] in (0, result[r][c]) for r in range(9) for c in range(9))


# -- permutations and subsets ----------------------------------------------------------


@given(values=st.lists(st.integers(-20, 20), unique=True, max_size=5))
def test_permutations_like_itertools(values):
    t = Tracer.none()
    a = t.array("a", values)
    found = permutations_and_subsets.permutations(a, t)
    assert sorted(found) == sorted(list(p) for p in permutations(values))
    assert a.to_list() == values  # every swap was undone


@given(values=st.lists(st.integers(-20, 20), unique=True, max_size=6))
def test_subsets_like_itertools(values):
    t = Tracer.none()
    found = permutations_and_subsets.subsets(t.array("a", values), t)
    expected = [list(c) for size in range(len(values) + 1) for c in combinations(values, size)]
    assert sorted(found) == sorted(expected)


import io  # noqa: E402
import json  # noqa: E402

import pytest  # noqa: E402

from topics.recursion import tower_of_hanoi  # noqa: E402


@given(st.integers(0, 9))
def test_tower_of_hanoi_moves_the_whole_tower_in_the_fewest_moves(discs):
    out = io.StringIO()
    t = Tracer(out)
    t.header("recursion/tower-of-hanoi", "test")
    pegs = t.pegs("towers", tower_of_hanoi.NAMES, discs)
    tower_of_hanoi.hanoi(pegs, t, discs, 0, 2, 1)  # an illegal move would raise
    assert [pegs.height(peg) for peg in range(3)] == [0, 0, discs]
    assert pegs.top(2) == (1 if discs else 0)
    moves = [json.loads(line).get("op") for line in out.getvalue().splitlines()].count("pegs.move")
    assert moves == 2**discs - 1


def test_pegs_refuse_a_larger_disc_on_a_smaller_one():
    pegs = Tracer.none().pegs("towers", ["A", "B", "C"], 2)
    pegs.move(0, 1)
    with pytest.raises(ValueError):
        pegs.move(0, 1)
    with pytest.raises(ValueError):
        pegs.move(2, 0)

# -- the call stack --------------------------------------------------------------------

import io  # noqa: E402
import json  # noqa: E402
import math  # noqa: E402

from topics.recursion import call_stack  # noqa: E402


@given(n=st.integers(0, 12))
def test_factorial_like_the_library(n):
    t = Tracer.none()
    results = t.array("results", [0] * (n + 1))
    assert call_stack.factorial(n, results, t) == math.factorial(n)
    assert results.to_list() == [math.factorial(k) for k in range(n + 1)]  # what each call returned


@given(values=st.lists(st.integers(-1000, 1000), max_size=30))
def test_sum_from_like_the_library(values):
    t = Tracer.none()
    sums = t.array("sums", [0] * (len(values) + 1))
    assert call_stack.sum_from(t.array("values", values), 0, sums, t) == sum(values)
    assert sums.to_list() == [sum(values[i:]) for i in range(len(values) + 1)]


def deepest_stack(input: dict) -> int:
    """Run the topic with a real tracer and return the largest number of frames on the stack at once."""
    out = io.StringIO()
    call_stack.run(input, Tracer(out))
    depth = deepest = 0
    for line in out.getvalue().splitlines():
        op = json.loads(line)["op"]
        depth += (op == "call") - (op == "return")
        assert depth >= 0
        deepest = max(deepest, depth)
    assert depth == 0  # every call returned
    return deepest


@given(n=st.integers(0, 12), values=st.lists(st.integers(-9, 9), max_size=20))
def test_stack_is_one_frame_deeper_than_the_input_is_long(n, values):
    assert deepest_stack({"n": n}) == n + 1
    assert deepest_stack({"values": values}) == len(values) + 1


# -- closest pair of points --------------------------------------------------------------

import io
import json
import math
from itertools import pairwise

from fuzzing.recursion import scattered_points
from topics.recursion import closest_pair_of_points

coordinate = st.one_of(st.integers(0, 30), st.integers(0, 300).map(lambda k: k / 10))
plane_points = st.lists(st.tuples(coordinate, coordinate), min_size=2, max_size=40)


def squared_distance(a, b) -> float:
    dx = b[0] - a[0]
    dy = b[1] - a[1]
    return dx * dx + dy * dy


def closest_by_brute_force(points) -> float:
    """The smallest squared distance, by measuring every pair."""
    return min(squared_distance(a, b) for a, b in combinations(points, 2))


def run_closest_pair(points) -> tuple[float, list[dict]]:
    """Return the squared distance between the two points found, and the trace."""
    out = io.StringIO()
    t = Tracer(out)
    plane = t.plane("plane", {"x_min": 0, "x_max": 30, "y_min": 0, "y_max": 30})
    for x, y in sorted(points):
        plane.add(x, y)
    a, b = closest_pair_of_points.closest_pair(plane, t, len(points))
    found = squared_distance((plane.x(a), plane.y(a)), (plane.x(b), plane.y(b)))
    return found, [json.loads(line) for line in out.getvalue().splitlines()]


@settings(deadline=None)
@given(points=plane_points)
def test_closest_pair_matches_brute_force(points):
    found, events = run_closest_pair(points)
    assert found == closest_by_brute_force(points)

    # The best distance only ever improves, and ends at the answer.
    best = [e["value"] for e in events if e["op"] == "var" and e["name"] == "best squared distance"]
    assert all(later < earlier for earlier, later in pairwise(best))
    assert best[-1] == found

    # Far fewer measurements than every pair: at most 3 in each smallest slab, and in each of the
    # log n levels of strips at most 7 for each point.
    n = len(points)
    measured = sum(1 for e in events if e["op"] == "plane.pair")
    assert measured <= 1.5 * n + 7 * n * math.ceil(math.log2(n))


@given(seed=st.integers(0, 2**32))
def test_closest_pair_trace_is_well_formed(seed):
    input = scattered_points(Prng(seed))
    out = io.StringIO()
    closest_pair_of_points.run(input, Tracer(out))
    events = [json.loads(line) for line in out.getvalue().splitlines()]

    # The points go onto the plane from left to right.
    placed = [(e["x"], e["y"]) for e in events if e["op"] == "plane.add"]
    assert placed == sorted(tuple(point) for point in input["points"])

    # Every call returns, and nothing is left drawn except the answer.
    depth = 0
    for e in events:
        depth += {"call": 1, "return": -1}.get(e["op"], 0)
        assert depth >= 0
    assert depth == 0
    answer = [e["points"][0] for e in events if e["op"] == "plane.mark" and e["state"] == "path"]
    if len(placed) < 2:
        assert answer == []
    else:
        assert len(answer) == 2
        assert squared_distance(placed[answer[0]], placed[answer[1]]) == closest_by_brute_force(placed)
        assert [e["points"] for e in events if e["op"] == "plane.path"][-2:] == [[], []]


def test_closest_pair_found_only_in_the_strip():
    """Each half is spread out, and the two nearest points face each other across the dividing line."""
    left = [(1, 2), (4, 11), (2, 20), (6, 27), (9, 6), (13, 16)]
    right = [(17, 15), (21, 4), (24, 22), (28, 10), (20, 28), (27, 1)]
    found, events = run_closest_pair(left + right)
    assert found == 17  # (13, 16) and (17, 15)
    calls = [e for e in events if e["op"] in ("call", "return")]
    last_improvement = max(k for k, e in enumerate(events) if e["op"] == "var")
    # By then both halves have returned: only the outermost call is still open.
    open_calls = sum(1 if e["op"] == "call" else -1 for e in events[:last_improvement] if e in calls)
    assert open_calls == 1


@given(value=st.floats(1e-12, 1e12))
def test_closest_pair_square_root_agrees_with_the_library(value):
    assert math.isclose(closest_pair_of_points.square_root(value), math.sqrt(value), rel_tol=1e-14)
