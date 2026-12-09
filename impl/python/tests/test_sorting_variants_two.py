"""Tree sort, patience sort, smoothsort, strand sort, MSD radix sort, dual-pivot quicksort and bogosort,
each checked against Python's built-in sort and against an independent model of what it should do."""

import io
import itertools
import json
from collections import Counter

import pytest
from hypothesis import given
from hypothesis import strategies as st

from algoviz import Prng, Tracer
from topics.sorting import (
    bogosort,
    dual_pivot_quicksort,
    msd_radix_sort,
    patience_sort,
    smoothsort,
    strand_sort,
    tree_sort,
)

VALUES = st.lists(st.integers(-1000, 1000), max_size=60)
FEW_DISTINCT = st.lists(st.integers(0, 3), max_size=40)

SORTS = {
    "tree-sort": tree_sort.tree_sort,
    "patience-sort": patience_sort.patience_sort,
    "smoothsort": smoothsort.smoothsort,
    "strand-sort": strand_sort.strand_sort,
    "dual-pivot-quicksort": dual_pivot_quicksort.dual_pivot_quicksort,
}


def events(sort, values: list[int]) -> tuple[list[dict], list[int]]:
    """The trace of one traced run, and the sorted result."""
    out = io.StringIO()
    t = Tracer(out)
    a = t.array("a", values)
    sort(a, t)
    return [json.loads(line) for line in out.getvalue().splitlines()], a.to_list()


def last_var(trace: list[dict], name: str):
    values = [e["value"] for e in trace if e["op"] == "var" and e["name"] == name]
    return values[-1] if values else None


@pytest.mark.parametrize("name", SORTS)
@given(values=st.one_of(VALUES, FEW_DISTINCT))
def test_sorts_like_builtin(name, values):
    t = Tracer.none()
    a = t.array("a", values)
    SORTS[name](a, t)
    assert a.to_list() == sorted(values)


@pytest.mark.parametrize("name", SORTS)
@given(values=st.lists(st.integers(0, 50), max_size=20))
def test_traced_run_sorts_too(name, values):
    """The traced structures behave like the untraced ones."""
    _, result = events(SORTS[name], values)
    assert result == sorted(values)


# -- tree sort -------------------------------------------------------------------------


def tree_height(values: list[int]) -> int:
    """Height of the binary search tree built by inserting the values in order, equal ones to the right."""
    tree: list[tuple[int, int]] = []  # (value, depth) of every node, as a plain list
    children: dict[tuple[int, str], int] = {}
    height = 0
    for v in values:
        if not tree:
            tree.append((v, 1))
            height = 1
            continue
        at = 0
        while True:
            side = "left" if v < tree[at][0] else "right"
            if (at, side) not in children:
                children[(at, side)] = len(tree)
                tree.append((v, tree[at][1] + 1))
                height = max(height, tree[at][1] + 1)
                break
            at = children[(at, side)]
    return height


@given(values=st.lists(st.integers(0, 30), max_size=25))
def test_tree_sort_builds_one_node_per_value_and_walks_down_the_tree(values):
    trace, _ = events(tree_sort.tree_sort, values)
    assert sum(e["op"] == "nodes.add" for e in trace) == len(values)
    # Each insertion reads one node per level it passes, so the deepest insertion reads height - 1 nodes.
    reads_per_insert = []
    count = 0
    for e in trace:
        if e["op"] == "nodes.read":
            count += 1
        elif e["op"] == "nodes.add":
            reads_per_insert.append(count)
            count = 0
    assert max(reads_per_insert, default=0) == max(tree_height(values) - 1, 0)


# -- patience sort ---------------------------------------------------------------------


def longest_increasing(values: list[int]) -> int:
    """Length of the longest strictly increasing subsequence, by the quadratic dynamic programme."""
    best = [1] * len(values)
    for i in range(len(values)):
        for j in range(i):
            if values[j] < values[i]:
                best[i] = max(best[i], best[j] + 1)
    return max(best, default=0)


@given(values=st.one_of(st.lists(st.integers(0, 40), max_size=30), FEW_DISTINCT))
def test_patience_sort_makes_one_pile_per_value_of_the_longest_increasing_subsequence(values):
    trace, _ = events(patience_sort.patience_sort, values)
    assert (last_var(trace, "pile count") or 0) == longest_increasing(values)
    marked = sorted(e["i"] for e in trace if e["op"] == "array.mark" and e["state"] == "path")
    chosen = [values[i] for i in marked]
    assert len(chosen) == longest_increasing(values)
    assert all(x < y for x, y in itertools.pairwise(chosen))


# -- smoothsort ------------------------------------------------------------------------


def comparisons(sort, values: list[int]) -> int:
    trace, _ = events(sort, values)
    return sum(e["op"] == "array.compare" for e in trace)


@given(values=st.lists(st.integers(0, 1000), max_size=300).map(sorted))
def test_smoothsort_is_linear_on_sorted_input(values):
    assert comparisons(smoothsort.smoothsort, values) <= 7 * len(values)


def test_smoothsort_leonardo_numbers():
    assert smoothsort.LEONARDO[:10] == [1, 1, 3, 5, 9, 15, 25, 41, 67, 109]


# -- strand sort -----------------------------------------------------------------------


def strand_count(values: list[int]) -> int:
    """How many strands the classic list formulation pulls."""
    rest = list(values)
    strands = 0
    while rest:
        strands += 1
        strand = [rest[0]]
        left = []
        for v in rest[1:]:
            if v >= strand[-1]:
                strand.append(v)
            else:
                left.append(v)
        rest = left
    return strands


@given(values=st.one_of(st.lists(st.integers(0, 40), max_size=30), FEW_DISTINCT))
def test_strand_sort_pulls_the_same_strands_as_the_list_version(values):
    trace, _ = events(strand_sort.strand_sort, values)
    assert (last_var(trace, "strands") or 0) == strand_count(values)


@given(values=st.lists(st.integers(0, 40), max_size=30))
def test_strand_sort_takes_as_many_strands_as_the_longest_decreasing_subsequence(values):
    assert strand_count(values) == longest_increasing([-v for v in values])


# -- MSD radix sort --------------------------------------------------------------------


@given(values=st.lists(st.integers(0, 99_999), max_size=60))
def test_msd_radix_sort_like_builtin(values):
    t = Tracer.none()
    a = t.array("a", values)
    msd_radix_sort.msd_radix_sort(a, t, max(values, default=0))
    assert a.to_list() == sorted(values)


@given(values=st.lists(st.integers(0, 999), min_size=1, max_size=30))
def test_msd_radix_sort_recurses_into_every_group_of_two_or_more(values):
    """One call per group of at least two values that agree on every digit above the current one."""
    out = io.StringIO()
    t = Tracer(out)
    a = t.array("a", values)
    msd_radix_sort.msd_radix_sort(a, t, max(values))
    calls = sum(json.loads(line)["op"] == "call" for line in out.getvalue().splitlines())
    width = len(str(max(values)))
    padded = [str(v).zfill(width) for v in values]
    expected = sum(
        1 for depth in range(width) for prefix, n in Counter(p[:depth] for p in padded).items() if n >= 2
    )
    assert calls == expected


# -- dual-pivot quicksort --------------------------------------------------------------


@given(values=st.lists(st.integers(0, 100), min_size=2, max_size=40))
def test_dual_pivot_partition_puts_both_pivots_in_their_final_places(values):
    trace, result = events(dual_pivot_quicksort.dual_pivot_quicksort, values)
    a = list(values)
    placed = []  # the first partition ends by marking where the two pivots landed
    for e in trace:
        if e["op"] == "array.swap":
            a[e["i"]], a[e["j"]] = a[e["j"]], a[e["i"]]
        if e["op"] == "array.mark" and e["state"] == "done":
            placed.append(e["i"])
            if len(placed) == 2:
                break
    lt, gt = placed
    low, high = sorted((values[0], values[-1]))
    assert (a[lt], a[gt]) == (low, high)
    assert all(x < low for x in a[:lt])
    assert all(low <= x <= high for x in a[lt + 1:gt])
    assert all(x > high for x in a[gt + 1:])
    assert result == sorted(values)


# -- bogosort --------------------------------------------------------------------------


def shuffles_needed(values: list[int], seed: int, cap: int) -> int:
    """Shuffle a plain list with the specified Prng until it is sorted, at most cap times."""
    items = list(values)
    prng = Prng(seed)
    shuffles = 0
    while items != sorted(items) and shuffles < cap:
        prng.shuffle(items)
        shuffles += 1
    return shuffles


@given(values=st.lists(st.integers(0, 5), max_size=5), seed=st.integers(0, 2**40), cap=st.integers(0, 80))
def test_bogosort_shuffles_like_the_specified_shuffle(values, seed, cap):
    out = io.StringIO()
    t = Tracer(out)
    a = t.array("a", values)
    done = bogosort.bogosort(a, Prng(seed), t, cap)
    trace = [json.loads(line) for line in out.getvalue().splitlines()]
    assert (last_var(trace, "shuffles") or 0) == shuffles_needed(values, seed, cap)
    assert sorted(a.to_list()) == sorted(values)
    assert done == (a.to_list() == sorted(values))


@given(values=st.lists(st.integers(0, 9), max_size=4), seed=st.integers(0, 2**40))
def test_bogosort_finishes_small_inputs_with_a_generous_cap(values, seed):
    t = Tracer.none()
    a = t.array("a", values)
    assert bogosort.bogosort(a, Prng(seed), t, 5000)
    assert a.to_list() == sorted(values)
