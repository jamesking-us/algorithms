"""Searching topics checked against independent, obviously correct computations."""

import bisect

import pytest
from hypothesis import given
from hypothesis import strategies as st

from algoviz import Tracer
from topics.searching import (
    binary_search,
    exponential_search,
    interpolation_search,
    linear_search,
    lower_and_upper_bound,
    quickselect,
    sliding_window,
    ternary_search,
    two_pointers,
)

VALUES = st.lists(st.integers(-40, 40), max_size=60)
SORTED_VALUES = VALUES.map(sorted)
TARGET = st.integers(-45, 45)

SORTED_SEARCHES = {
    "binary-search": binary_search.binary_search,
    "interpolation-search": interpolation_search.interpolation_search,
    "exponential-search": exponential_search.exponential_search,
}


@given(values=VALUES, target=TARGET)
def test_linear_search_finds_the_first_occurrence(values, target):
    t = Tracer.none()
    expected = values.index(target) if target in values else -1
    assert linear_search.linear_search(t.array("a", values), t, target) == expected


@pytest.mark.parametrize("name", SORTED_SEARCHES)
@given(values=SORTED_VALUES, target=TARGET)
def test_sorted_search_finds_the_target_exactly_when_present(name, values, target):
    t = Tracer.none()
    index = SORTED_SEARCHES[name](t.array("a", values), t, target)
    if target in values:
        assert 0 <= index < len(values) and values[index] == target
    else:
        assert index == -1


@given(values=SORTED_VALUES, target=TARGET)
def test_bounds_match_bisect(values, target):
    t = Tracer.none()
    a = t.array("a", values)
    assert lower_and_upper_bound.lower_bound(a, target) == bisect.bisect_left(values, target)
    assert lower_and_upper_bound.upper_bound(a, target) == bisect.bisect_right(values, target)
    lower, upper = lower_and_upper_bound.equal_range(a, t, target)
    assert upper - lower == values.count(target)
    assert values[lower:upper] == [target] * (upper - lower)


@given(values=SORTED_VALUES, target=st.integers(-90, 90))
def test_two_pointers_agrees_with_trying_every_pair(values, target):
    t = Tracer.none()
    n = len(values)
    exists = any(values[i] + values[j] == target for i in range(n) for j in range(i + 1, n))
    left, right = two_pointers.pair_with_sum(t.array("a", values), t, target)
    if exists:
        assert 0 <= left < right < n and values[left] + values[right] == target
    else:
        assert (left, right) == (-1, -1)


@given(values=st.lists(st.integers(-40, 40), min_size=1, max_size=60), data=st.data())
def test_sliding_window_agrees_with_summing_every_window(values, data):
    k = data.draw(st.integers(1, len(values)))
    t = Tracer.none()
    expected = max(sum(values[start:start + k]) for start in range(len(values) - k + 1))
    assert sliding_window.max_window_sum(t.array("a", values), t, k) == expected


@given(values=st.lists(st.integers(-40, 40), min_size=1, max_size=60), data=st.data())
def test_quickselect_agrees_with_sorting(values, data):
    k = data.draw(st.integers(0, len(values) - 1))
    t = Tracer.none()
    a = t.array("a", values)
    assert quickselect.quickselect(a, t, k) == sorted(values)[k]
    after = a.to_list()
    assert sorted(after) == sorted(values)
    assert all(x <= after[k] for x in after[:k]) and all(x >= after[k] for x in after[k:])


@st.composite
def unimodal(draw):
    """Distinct values that strictly rise to a peak and strictly fall after it."""
    distinct = sorted(draw(st.lists(st.integers(-100, 100), min_size=1, max_size=60, unique=True)))
    peak = distinct.pop()
    goes_left = draw(st.lists(st.booleans(), min_size=len(distinct), max_size=len(distinct)))
    rising = [v for v, left in zip(distinct, goes_left) if left]
    falling = [v for v, left in zip(distinct, goes_left) if not left]
    return rising + [peak] + falling[::-1]


@given(values=unimodal())
def test_ternary_search_finds_the_maximum(values):
    t = Tracer.none()
    assert ternary_search.ternary_search(t.array("a", values)) == values.index(max(values))


@given(n=st.integers(1, 60), descending=st.booleans())
def test_ternary_search_on_monotonic_input(n, descending):
    values = list(range(n, 0, -1)) if descending else list(range(n))
    t = Tracer.none()
    assert ternary_search.ternary_search(t.array("a", values)) == (0 if descending else n - 1)
