"""More recursion, backtracking and divide-and-conquer topics, checked against brute force or a defining property."""

import io
import json
from itertools import combinations, combinations_with_replacement, pairwise

from hypothesis import given, settings
from hypothesis import strategies as st

from algoviz import Prng, Tracer
from fuzzing.recursion_extended import (
    board_and_start,
    buildings,
    exact_cover_instance,
    shape_and_depth,
    small_integers,
    values_and_k,
)
from topics.recursion import (
    combinations as combinations_topic,
)
from topics.recursion import (
    counting_inversions,
    dancing_links,
    gray_code,
    integer_partitions,
    knights_tour,
    maximum_subarray_divide_and_conquer,
    recursive_fractals,
    skyline_problem,
)

# -- combinations ----------------------------------------------------------------------


@given(seed=st.integers(0, 2**32))
def test_combinations_match_itertools_in_order(seed):
    input = values_and_k(Prng(seed))
    t = Tracer.none()
    found = combinations_topic.combinations(t.array("values", input["values"]), t, input["k"])
    assert found == [list(c) for c in combinations(input["values"], input["k"])]


# -- gray code -------------------------------------------------------------------------


@given(bits=st.integers(1, 6))
def test_gray_code_rows_change_one_bit_and_match_the_formula(bits):
    t = Tracer.none()
    rows = [str(i) for i in range(1 << bits)]
    codes = t.table("codes", rows, [f"b{c}" for c in range(bits)] + ["value", "formula"])
    gray_code.reflect_and_prefix(codes, t, bits)
    gray_code.check_with_formula(codes)
    seen = []
    for i in range(1 << bits):
        code = 0
        for c in range(bits):
            code = 2 * code + codes.value(i, c)
        assert codes.value(i, bits) == code
        assert codes.value(i, bits + 1) == i ^ (i >> 1)
        seen.append(code)
    assert sorted(seen) == list(range(1 << bits))  # every code exactly once
    assert seen[0] == 0
    for before, after in pairwise(seen):
        assert (before ^ after).bit_count() == 1


# -- maximum subarray ------------------------------------------------------------------


@given(seed=st.integers(0, 2**32))
def test_maximum_subarray_matches_brute_force(seed):
    values = small_integers(Prng(seed))["values"]
    t = Tracer.none()
    lo, hi, total = maximum_subarray_divide_and_conquer.max_subarray(t.array("values", values), t)
    assert total == max(sum(values[i : j + 1]) for i in range(len(values)) for j in range(i, len(values)))
    assert 0 <= lo <= hi < len(values)
    assert sum(values[lo : hi + 1]) == total


# -- counting inversions ---------------------------------------------------------------


@given(seed=st.integers(0, 2**32))
def test_counting_inversions_matches_brute_force_and_sorts(seed):
    values = small_integers(Prng(seed))["values"]
    t = Tracer.none()
    a = t.array("values", values)
    count = counting_inversions.count_inversions(a, t)
    assert count == sum(1 for i, j in combinations(range(len(values)), 2) if values[i] > values[j])
    assert a.to_list() == sorted(values)


# -- integer partitions ----------------------------------------------------------------


def partitions_by_brute_force(n: int) -> list[list[int]]:
    """Every multiset of positive parts summing to n, largest part first, in reverse lexicographic order."""
    if n == 0:
        return [[]]
    found = []
    for length in range(1, n + 1):
        for parts in combinations_with_replacement(range(1, n + 1), length):
            if sum(parts) == n:
                found.append(sorted(parts, reverse=True))
    return sorted(found, reverse=True)


@settings(deadline=None)
@given(n=st.integers(0, 12))
def test_integer_partitions_list_and_count(n):
    t = Tracer.none()
    found = integer_partitions.integer_partitions(t, n)
    assert found == partitions_by_brute_force(n)
    p = t.table("counts", [str(m) for m in range(n + 1)], [str(k) for k in range(n + 1)])
    assert integer_partitions.count_partitions(p, n) == len(found)


# -- knight's tour ---------------------------------------------------------------------


def tour_exists_by_brute_force(n: int, start: tuple[int, int]) -> bool:
    """Plain depth-first search over every path, with no ordering rule. Only for tiny boards."""
    seen = {start}

    def extend(r: int, c: int) -> bool:
        if len(seen) == n * n:
            return True
        for dr, dc in [(1, 2), (2, 1), (-1, 2), (-2, 1), (1, -2), (2, -1), (-1, -2), (-2, -1)]:
            square = (r + dr, c + dc)
            if 0 <= square[0] < n and 0 <= square[1] < n and square not in seen:
                seen.add(square)
                if extend(*square):
                    return True
                seen.remove(square)
        return False

    return extend(*start)


def solve_tour(n: int, start: list[int]):
    t = Tracer.none()
    board = t.table("board", [str(r) for r in range(n)], [str(c) for c in range(n)])
    return knights_tour.knights_tour(board, t, start[0], start[1]), board


@settings(deadline=None, max_examples=60)
@given(seed=st.integers(0, 2**32))
def test_knights_tour_is_a_tour_or_none_exists(seed):
    input = board_and_start(Prng(seed))
    n, start = input["n"], input["start"]
    found, board = solve_tour(n, start)
    if not found:
        assert n <= 4 and not tour_exists_by_brute_force(n, tuple(start))
        return
    where = {board.value(r, c): (r, c) for r in range(n) for c in range(n)}
    assert sorted(where) == list(range(1, n * n + 1))  # every square numbered once
    assert where[1] == tuple(start)
    for move in range(1, n * n):
        (r1, c1), (r2, c2) = where[move], where[move + 1]
        assert sorted([abs(r1 - r2), abs(c1 - c2)]) == [1, 2]


def test_knights_tour_gives_up_from_the_minority_colour_of_a_five_by_five_board():
    """An open tour of 25 squares starts and ends on the colour with 13 squares, so none starts elsewhere."""
    found, _ = solve_tour(5, [0, 1])
    assert not found


# -- dancing links ---------------------------------------------------------------------


def exact_covers_by_brute_force(values: list[list[int | None]]) -> list[list[int]]:
    """Every set of rows whose 1s fall in each column exactly once."""
    found = []
    columns = len(values[0])
    for size in range(len(values) + 1):
        for chosen in combinations(range(len(values)), size):
            if all(sum(1 for r in chosen if values[r][c]) == 1 for c in range(columns)):
                found.append(list(chosen))
    return sorted(found)


@given(seed=st.integers(0, 2**32))
def test_dancing_links_finds_every_exact_cover_and_restores_the_links(seed):
    spec = exact_cover_instance(Prng(seed))["options"]
    t = Tracer.none()
    links = dancing_links.DancingLinks(t.grid("options", spec), t.table("sizes", ["size"], spec["col_labels"]), t,
                                       spec["row_labels"])
    before = (list(links.left), list(links.right), list(links.up), list(links.down), list(links.size))
    links.search()
    assert sorted(links.solutions) == exact_covers_by_brute_force(spec["values"])
    assert (links.left, links.right, links.up, links.down, links.size) == before  # every unlink was undone


# -- recursive fractals ----------------------------------------------------------------


def recorded(run, input: dict) -> list[dict]:
    out = io.StringIO()
    run(input, Tracer(out))
    return [json.loads(line) for line in out.getvalue().splitlines()]


@given(seed=st.integers(0, 2**32))
def test_fractals_draw_the_right_number_of_pieces(seed):
    input = shape_and_depth(Prng(seed))
    depth = input["depth"]
    t = Tracer.none()
    plane = t.plane("plane", input["plane"])
    pieces = recursive_fractals.draw_fractal(plane, t, input["shape"], depth)
    expected = {
        "koch": 4**depth,
        "snowflake": 3 * 4**depth,
        "sierpinski": 3**depth,
        "h-tree": (4 ** (depth + 1) - 1) // 3,
    }[input["shape"]]
    assert pieces == expected


@given(depth=st.integers(0, 4))
def test_koch_curve_ends_where_a_straight_segment_would_and_snowflake_closes(depth):
    plane = {"x_min": 0, "x_max": 90, "y_min": 0, "y_max": 30}
    curve = [e for e in recorded(recursive_fractals.run, {"shape": "koch", "depth": depth, "plane": plane}) if e["op"] == "plane.extend"]
    (x0, y0), (x1, y1) = (curve[0]["x"], curve[0]["y"]), (curve[-1]["x"], curve[-1]["y"])
    assert abs(x1 - x0 - 72) < 1e-9 and abs(y1 - y0) < 1e-9
    flake = [e for e in recorded(recursive_fractals.run, {"shape": "snowflake", "depth": depth, "plane": plane}) if e["op"] == "plane.extend"]
    assert abs(flake[-1]["x"] - flake[0]["x"]) < 1e-9 and abs(flake[-1]["y"] - flake[0]["y"]) < 1e-9


# -- skyline ---------------------------------------------------------------------------


def skyline_by_brute_force(blocks: list[list[int]]) -> list[tuple[int, int]]:
    """The height just right of every wall, keeping only the walls where the height changes."""
    walls = sorted({x for left, right, _ in blocks for x in (left, right)})
    key_points = []
    for x in walls:
        height = max([h for left, right, h in blocks if left <= x < right], default=0)
        if not key_points or key_points[-1][1] != height:
            key_points.append((x, height))
    return key_points


@given(seed=st.integers(0, 2**32))
def test_skyline_matches_brute_force(seed):
    input = buildings(Prng(seed))
    t = Tracer.none()
    plane = t.plane("city", input["plane"])
    assert skyline_problem.skyline(plane, t, input["buildings"]) == skyline_by_brute_force(input["buildings"])
