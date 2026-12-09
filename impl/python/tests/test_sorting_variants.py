"""Cocktail shaker, comb, gnome, odd-even, cycle, pancake, pigeonhole and stooge sort, each checked against
Python's built-in sort and against a property that an independent count or a different algorithm gives."""

import io
import json

import pytest
from hypothesis import given
from hypothesis import strategies as st

from algoviz import Tracer
from topics.sorting import (
    cocktail_shaker_sort,
    comb_sort,
    cycle_sort,
    gnome_sort,
    insertion_sort,
    odd_even_sort,
    pancake_sort,
    pigeonhole_sort,
    stooge_sort,
)

VALUES = st.lists(st.integers(-1000, 1000), max_size=60)
# Few distinct values, so that duplicates meet often.
REPEATS = st.lists(st.integers(0, 4), max_size=60)

# Each topic with its sort function, called as sort(a, t).
SORTS = {
    "cocktail-shaker-sort": (cocktail_shaker_sort, cocktail_shaker_sort.cocktail_shaker_sort),
    "comb-sort": (comb_sort, comb_sort.comb_sort),
    "gnome-sort": (gnome_sort, lambda a, t: gnome_sort.gnome_sort(a)),
    "odd-even-sort": (odd_even_sort, odd_even_sort.odd_even_sort),
    "cycle-sort": (cycle_sort, cycle_sort.cycle_sort),
    "pancake-sort": (pancake_sort, pancake_sort.pancake_sort),
    "pigeonhole-sort": (pigeonhole_sort, pigeonhole_sort.pigeonhole_sort),
    "stooge-sort": (stooge_sort, stooge_sort.stooge_sort),
}
SMALL = st.lists(st.integers(-1000, 1000), max_size=9)  # stooge sort is too slow for more


def events(module, values: list[int]) -> list[dict]:
    """The trace events of one run of a topic."""
    out = io.StringIO()
    module.run({"values": values}, Tracer(out))
    return [json.loads(line) for line in out.getvalue().splitlines()]


def variable(trace: list[dict], name: str) -> list:
    """Every value a named variable took, in order."""
    return [event["value"] for event in trace if event["op"] == "var" and event["name"] == name]


def ops(trace: list[dict], op: str, id: str = "a") -> list[dict]:
    return [event for event in trace if event["op"] == op and event.get("id") == id]


def inversions(values: list[int]) -> int:
    """Pairs in the wrong order, counted the slow and obvious way."""
    n = len(values)
    return sum(1 for i in range(n) for j in range(i + 1, n) if values[i] > values[j])


@pytest.mark.parametrize("name", SORTS)
@given(data=st.data())
def test_sorts_like_builtin(name, data):
    values = data.draw(SMALL if name == "stooge-sort" else st.one_of(VALUES, REPEATS))
    t = Tracer.none()
    a = t.array("a", values)
    SORTS[name][1](a, t)
    assert a.to_list() == sorted(values)


@pytest.mark.parametrize("name", SORTS)
@given(data=st.data())
def test_trace_ends_with_every_value_marked_done(name, data):
    values = data.draw(SMALL if name == "stooge-sort" else st.one_of(VALUES, REPEATS))
    final = {}
    for event in ops(events(SORTS[name][0], values), "array.mark"):
        final[event["i"]] = event["state"]
    assert final == {i: "done" for i in range(len(values))}


# -- the exchange sorts: every swap of neighbours removes exactly one inversion -------------


@pytest.mark.parametrize("module", [cocktail_shaker_sort, gnome_sort, odd_even_sort])
@given(values=st.one_of(VALUES, REPEATS))
def test_neighbour_swaps_equal_inversions(module, values):
    swaps = ops(events(module, values), "array.swap")
    assert all(abs(swap["i"] - swap["j"]) == 1 for swap in swaps)
    assert len(swaps) == inversions(values)


@given(distinct=st.sets(st.integers(-1000, 1000), min_size=4, max_size=40))
def test_cocktail_shaker_brings_a_turtle_home_in_one_backward_pass(distinct):
    """Sorted but for the smallest value at the end: bubble sort needs n-1 passes, cocktail shaker sort three."""
    ordered = sorted(distinct)
    assert variable(events(cocktail_shaker_sort, ordered[1:] + ordered[:1]), "passes")[-1] == 3


@given(values=st.one_of(VALUES, REPEATS))
def test_gnome_sort_makes_the_swaps_of_insertion_sort(values):
    """The gnome walking back is insertion sort sinking a value: the same swaps, in the same order."""
    gnome = [(swap["i"], swap["j"]) for swap in ops(events(gnome_sort, values), "array.swap")]
    insertion = [(swap["i"], swap["j"]) for swap in ops(events(insertion_sort, values), "array.swap")]
    assert gnome == insertion


# -- comb sort -------------------------------------------------------------------------------


@given(values=st.one_of(VALUES, REPEATS))
def test_comb_sort_gaps_shrink_by_thirteen_tenths(values):
    gaps = variable(events(comb_sort, values), "gap")
    expected, gap = [], len(values)
    while gap > 1:
        gap = max(1, gap * 10 // 13)
        expected.append(gap)
    if not expected:
        expected = [1]
    assert gaps[: len(expected)] == expected
    assert all(gap == 1 for gap in gaps[len(expected) :])


# -- odd-even transposition sort ------------------------------------------------------------


@given(values=st.one_of(VALUES, REPEATS))
def test_odd_even_phases_compare_disjoint_pairs_and_never_exceed_n(values):
    trace = events(odd_even_sort, values)
    phases = variable(trace, "phase")
    assert len(phases) <= len(values)
    phase_pairs: list[list[int]] = []
    for event in trace:
        if event["op"] == "var" and event["name"] == "phase":
            phase_pairs.append([])
        elif event["op"] == "array.compare":
            phase_pairs[-1].extend([event["i"], event["j"]])
    for k, positions in enumerate(phase_pairs):
        assert len(positions) == len(set(positions))  # no position in two pairs of one phase
        pairs = zip(positions[::2], positions[1::2])
        assert all(min(pair) % 2 == k % 2 for pair in pairs)  # pairs start at 0, then at 1


@given(values=st.lists(st.integers(0, 1), max_size=16))
def test_odd_even_network_sorts_every_zero_one_input_in_n_phases(values):
    """The 0-1 principle: a comparator network that sorts every list of zeros and ones sorts everything."""
    a = Tracer.none().array("a", values)
    odd_even_sort.odd_even_sort(a, Tracer.none())
    assert a.to_list() == sorted(values)


# -- cycle sort ------------------------------------------------------------------------------


@given(values=st.one_of(VALUES, REPEATS))
def test_cycle_sort_writes_only_the_values_out_of_place(values):
    """The fewest writes possible: one for every position whose value differs from the sorted one, and none elsewhere."""
    trace = events(cycle_sort, values)
    writes = ops(trace, "array.set")
    out_of_place = [i for i, (v, w) in enumerate(zip(values, sorted(values))) if v != w]
    assert sorted(write["i"] for write in writes) == out_of_place
    assert variable(trace, "writes")[-1] == len(out_of_place)


# -- pancake sort ----------------------------------------------------------------------------


@given(values=st.one_of(VALUES, REPEATS))
def test_pancake_sort_only_reverses_prefixes(values):
    trace = events(pancake_sort, values)
    flip_end = None
    flips = 0
    for event in trace:
        if event["op"] == "array.range" and event["name"] == "flip":
            if event["lo"] <= event["hi"]:
                assert event["lo"] == 0
                flip_end = event["hi"]
                flips += 1
            else:
                flip_end = None
        elif event["op"] == "array.swap":
            assert flip_end is not None and event["i"] + event["j"] == flip_end
    assert flips == variable(trace, "flips")[-1]
    assert flips <= max(0, 2 * len(values) - 3)


# -- pigeonhole sort -------------------------------------------------------------------------


@given(values=st.lists(st.integers(-50, 50), max_size=40))
def test_pigeonhole_sort_has_one_hole_per_value_in_the_range(values):
    trace = events(pigeonhole_sort, values)
    holes = [event["count"] for event in trace if event["op"] == "buckets.new"]
    assert holes == ([max(values) - min(values) + 1] if values else [])
    # Every value goes into the hole numbered by its distance from the smallest value.
    puts = [(event["bucket"], event["key"]) for event in trace if event["op"] == "buckets.put"]
    assert puts == [(v - min(values), v) for v in values]


# -- stooge sort -----------------------------------------------------------------------------


def stooge_calls(n: int) -> int:
    """C(n) = 1 + 3 C(n - floor(n/3)) for n > 2, and 1 otherwise."""
    return 1 if n <= 2 else 1 + 3 * stooge_calls(n - n // 3)


@given(values=st.one_of(SMALL, st.lists(st.integers(0, 2), max_size=11)))
def test_stooge_sort_like_builtin_with_the_expected_number_of_calls(values):
    t = Tracer.none()
    a = t.array("a", values)
    stooge_sort.stooge_sort(a, t)
    assert a.to_list() == sorted(values)
    if values:
        calls = [event for event in events(stooge_sort, values) if event["op"] == "call"]
        assert len(calls) == stooge_calls(len(values))


def test_stooge_call_counts():
    assert [stooge_calls(n) for n in range(1, 11)] == [1, 1, 4, 13, 40, 40, 121, 121, 121, 364]
