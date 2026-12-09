"""The searching techniques checked against brute force and the standard library."""

import itertools
import math
from collections import Counter

from hypothesis import given
from hypothesis import strategies as st

from algoviz import Tracer
from topics.searching import (
    binary_search_the_answer,
    boyer_moore_majority_vote,
    dutch_national_flag,
    fibonacci_search,
    floyd_cycle_finding,
    jump_search,
    meet_in_the_middle,
    prefix_sums,
    saddleback_search,
)

SORTED_VALUES = st.lists(st.integers(-40, 40), max_size=60).map(sorted)
TARGET = st.integers(-45, 45)


def check_search(search, values, target):
    t = Tracer.none()
    index = search(t.array("a", values), t, target)
    if target in values:
        assert 0 <= index < len(values) and values[index] == target
    else:
        assert index == -1


@given(values=SORTED_VALUES, target=TARGET)
def test_jump_search_finds_the_target_exactly_when_present(values, target):
    check_search(jump_search.jump_search, values, target)


@given(n=st.integers(0, 5000))
def test_integer_square_root_matches_math_isqrt(n):
    assert jump_search.integer_sqrt(n) == math.isqrt(n)


@given(values=SORTED_VALUES, target=TARGET)
def test_fibonacci_search_finds_the_target_exactly_when_present(values, target):
    check_search(fibonacci_search.fibonacci_search, values, target)


def days_needed(weights, capacity):
    days, load = 1, 0
    for weight in weights:
        if load + weight > capacity:
            days, load = days + 1, 0
        load += weight
    return days


@given(weights=st.lists(st.integers(1, 30), min_size=1, max_size=15), data=st.data())
def test_least_capacity_is_the_first_capacity_that_works(weights, data):
    days = data.draw(st.integers(1, len(weights) + 2))
    t = Tracer.none()
    answer = binary_search_the_answer.least_capacity(t.array("weights", weights), t, days)
    expected = next(c for c in range(max(weights), sum(weights) + 1) if days_needed(weights, c) <= days)
    assert answer == expected


@given(values=st.lists(st.integers(0, 99), max_size=20), data=st.data())
def test_floyd_finds_the_cycle_start_and_length(values, data):
    cycle_start = data.draw(st.integers(-1, len(values) - 1)) if values else -1
    t = Tracer.none()
    nodes = t.nodes("list", layout="list")
    head = floyd_cycle_finding.build(nodes, values, cycle_start)
    start, length = floyd_cycle_finding.find_cycle(nodes, t, head)
    if cycle_start < 0:
        assert start is None and length == 0
    else:
        assert start.id == cycle_start and length == len(values) - cycle_start


@given(values=st.lists(st.integers(0, 5), max_size=40))
def test_majority_vote_agrees_with_counting(values):
    t = Tracer.none()
    counts = Counter(values)
    winners = [value for value, count in counts.items() if 2 * count > len(values)]
    expected = winners[0] if winners else -1
    assert boyer_moore_majority_vote.majority(t.array("a", values), t) == expected


@given(values=st.lists(st.integers(0, 2), max_size=40))
def test_dutch_national_flag_sorts(values):
    t = Tracer.none()
    a = t.array("a", values)
    dutch_national_flag.three_way_partition(a)
    assert a.to_list() == sorted(values)


@given(values=st.lists(st.integers(-50, 50), min_size=1, max_size=30), data=st.data())
def test_range_sums_match_slicing(values, data):
    t = Tracer.none()
    a = t.array("values", values)
    prefix = t.array("prefix", [0] * (len(values) + 1))
    prefix_sums.build_prefix(a, prefix)
    assert prefix.to_list() == [0] + list(itertools.accumulate(values))
    lo = data.draw(st.integers(0, len(values) - 1))
    hi = data.draw(st.integers(lo, len(values) - 1))
    assert prefix_sums.range_sum(a, prefix, t, lo, hi) == sum(values[lo:hi + 1])


@given(values=st.lists(st.integers(-50, 50), min_size=1, max_size=30), data=st.data())
def test_difference_array_updates_match_adding_one_by_one(values, data):
    n = len(values)
    updates = []
    for _ in range(data.draw(st.integers(0, 6))):
        lo = data.draw(st.integers(0, n - 1))
        hi = data.draw(st.integers(lo, n - 1))
        updates.append([lo, hi, data.draw(st.integers(-9, 9))])
    expected = list(values)
    for lo, hi, delta in updates:
        for i in range(lo, hi + 1):
            expected[i] += delta
    t = Tracer.none()
    a = t.array("values", values)
    prefix_sums.apply_updates(a, t, updates)
    assert a.to_list() == expected


@given(
    table=st.integers(1, 5).flatmap(
        lambda cols: st.lists(st.lists(st.integers(-20, 20), min_size=cols, max_size=cols), min_size=1, max_size=5)
    ),
    data=st.data(),
)
def test_rectangle_sums_match_adding_the_cells(table, data):
    rows, cols = len(table), len(table[0])
    t = Tracer.none()
    grid = t.grid("table", {"values": table})
    prefix = t.table("prefix", prefix_sums.numbered(rows + 1), prefix_sums.numbered(cols + 1))
    prefix_sums.build_prefix_2d(grid, prefix)
    r1 = data.draw(st.integers(0, rows - 1))
    r2 = data.draw(st.integers(r1, rows - 1))
    c1 = data.draw(st.integers(0, cols - 1))
    c2 = data.draw(st.integers(c1, cols - 1))
    expected = sum(table[r][c] for r in range(r1, r2 + 1) for c in range(c1, c2 + 1))
    assert prefix_sums.rectangle_sum(grid, prefix, t, [r1, c1, r2, c2]) == expected


@st.composite
def sorted_matrices(draw):
    """Rows and columns both non-decreasing: each cell is at least its upper and left neighbours."""
    rows, cols = draw(st.integers(1, 6)), draw(st.integers(1, 6))
    matrix = [[0] * cols for _ in range(rows)]
    for r in range(rows):
        for c in range(cols):
            floor = max(matrix[r - 1][c] if r else -10, matrix[r][c - 1] if c else -10)
            matrix[r][c] = floor + draw(st.integers(0, 4))
    return matrix


@given(matrix=sorted_matrices(), target=st.integers(-12, 60))
def test_saddleback_finds_the_target_exactly_when_present(matrix, target):
    t = Tracer.none()
    r, c = saddleback_search.saddleback_search(t.grid("matrix", {"values": matrix}), t, target)
    if any(target in row for row in matrix):
        assert matrix[r][c] == target
    else:
        assert (r, c) == (-1, -1)


@given(values=st.lists(st.integers(1, 40), max_size=10), target=st.integers(0, 200))
def test_meet_in_the_middle_agrees_with_trying_every_subset(values, target):
    t = Tracer.none()
    expected = any(
        sum(subset) == target for size in range(len(values) + 1) for subset in itertools.combinations(values, size)
    )
    assert meet_in_the_middle.subset_sum(t.array("values", values), t, target) == expected


@given(values=st.lists(st.integers(-30, 30), max_size=8))
def test_sorted_subset_sums_match_sorting_every_subset_sum(values):
    t = Tracer.none()
    n = len(values)
    sums = t.array("sums", [0] * 2**n)
    masks = [0] * 2**n
    meet_in_the_middle.sorted_subset_sums(t.array("values", values), 0, n, sums, masks)
    expected = sorted(sum(values[k] for k in range(n) if mask >> k & 1) for mask in range(2**n))
    assert sums.to_list() == expected
    assert sorted(masks) == list(range(2**n))
    for j, mask in enumerate(masks):
        assert sum(values[k] for k in range(n) if mask >> k & 1) == sums.peek(j)
