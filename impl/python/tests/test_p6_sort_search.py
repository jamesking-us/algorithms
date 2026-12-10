"""Binary insertion sort, bead sort, library sort, flashsort and Batcher's odd-even mergesort against Python's
sort; rotated-array search, peak finding, the k-th of two sorted arrays and fractional cascading against
brute force and the bisect module."""

import bisect
import io
import itertools
import json

import pytest
from hypothesis import given
from hypothesis import strategies as st

from algoviz import Prng, Tracer
from fuzzing import GENERATORS
from topics.searching import (
    fractional_cascading,
    kth_of_two_sorted_arrays,
    peak_finding,
    rotated_array_search,
)
from topics.sorting import (
    batcher_odd_even_mergesort,
    bead_sort,
    binary_insertion_sort,
    flashsort,
    library_sort,
)

VALUES = st.lists(st.integers(-1000, 1000), max_size=50)
FEW_DISTINCT = st.lists(st.integers(0, 3), max_size=40)


def trace(topic, input: dict) -> list[dict]:
    """The events of one traced run of a topic's `run`."""
    out = io.StringIO()
    topic.run(input, Tracer(out))
    return [json.loads(line) for line in out.getvalue().splitlines()]


def final_array(events: list[dict], id: str) -> list[int]:
    """Replay the array events of one array to get its final contents."""
    values: list[int] = []
    for e in events:
        if e.get("id") != id:
            continue
        if e["op"] == "array.new":
            values = list(e["values"])
        elif e["op"] == "array.set":
            values[e["i"]] = e["value"]
        elif e["op"] == "array.swap":
            values[e["i"]], values[e["j"]] = values[e["j"]], values[e["i"]]
    return values


def count(events: list[dict], op: str) -> int:
    return sum(1 for e in events if e["op"] == op)


# -- binary insertion sort -----------------------------------------------------------


@given(values=st.one_of(VALUES, FEW_DISTINCT))
def test_binary_insertion_sort_sorts(values):
    t = Tracer.none()
    a = t.array("a", values)
    binary_insertion_sort.binary_insertion_sort(a, t)
    assert a.to_list() == sorted(values)


class KeyedArray:
    """Stands in for a traced array of (key, position) records that compares by key alone."""

    def __init__(self, records):
        self.items = list(records)

    def size(self):
        return len(self.items)

    def get(self, i):
        return self.items[i]

    def set(self, i, value):
        self.items[i] = value

    def less(self, i, j):
        return self.items[i][0] < self.items[j][0]

    def range(self, *args):
        pass

    pointer = mark = range


@given(keys=st.lists(st.integers(0, 4), max_size=30))
def test_binary_insertion_sort_is_stable(keys):
    """Equal keys keep their original order."""
    a = KeyedArray((key, position) for position, key in enumerate(keys))
    binary_insertion_sort.binary_insertion_sort(a, Tracer.none())
    assert a.items == sorted((key, position) for position, key in enumerate(keys))


@given(values=st.lists(st.integers(0, 99), min_size=1, max_size=30))
def test_binary_insertion_sort_probes_are_logarithmic(values):
    """Round i makes at most ceil(log2(i + 1)) comparisons; the shifts equal the number of inversions."""
    events = trace(binary_insertion_sort, {"values": values})
    n = len(values)
    bound = sum((i).bit_length() for i in range(1, n))  # ceil(log2(i + 1)) = bit_length(i)
    assert count(events, "array.compare") <= bound
    inversions = sum(1 for i, j in itertools.combinations(range(n), 2) if values[i] > values[j])
    shifts = [e["value"] for e in events if e["op"] == "var" and e["name"] == "shifts"]
    assert (shifts[-1] if shifts else 0) == inversions
    assert final_array(events, "a") == sorted(values)


# -- bead sort -----------------------------------------------------------------------


@given(values=st.lists(st.integers(0, 12), min_size=1, max_size=12))
def test_bead_sort_sorts(values):
    events = trace(bead_sort, {"values": values})
    assert final_array(events, "a") == sorted(values)


@given(values=st.lists(st.integers(0, 12), min_size=1, max_size=12))
def test_bead_sort_keeps_every_bead(values):
    """Replay the bead table: after the fall, each rod's beads are piled at the bottom and none is lost."""
    events = trace(bead_sort, {"values": values})
    beads: set[tuple[int, int]] = set()
    for e in events:
        if e["op"] == "grid.text":
            beads.add((e["r"], e["c"]))
        elif e["op"] == "grid.set" and e["value"] is None:
            beads.discard((e["r"], e["c"]))
    n = len(values)
    assert len(beads) == sum(values)
    for c in range(max(values)):
        rows = sorted(r for r, cc in beads if cc == c)
        assert rows == list(range(n - len(rows), n))


# -- library sort --------------------------------------------------------------------


@given(values=st.one_of(VALUES, FEW_DISTINCT))
def test_library_sort_sorts(values):
    events = trace(library_sort, {"values": values})
    assert final_array(events, "a") == sorted(values)


@given(values=st.lists(st.integers(0, 99), max_size=40))
def test_library_sort_shelf_stays_sorted(values):
    """Replay the shelf: after every write, the values on it, gaps skipped, are in rising order."""
    events = trace(library_sort, {"values": values})
    shelf: dict[int, int] = {}
    for e in events:
        if e["op"] == "grid.set" and e["id"] == "shelf":
            if e["value"] is None:
                del shelf[e["c"]]
            else:
                shelf[e["c"]] = e["value"]
            in_order = [shelf[c] for c in sorted(shelf)]
            # A shift writes a value next to its copy before the gap is filled, so allow equal neighbours.
            assert in_order == sorted(in_order)
    assert sorted(shelf.values()) == sorted(values)
    assert all(c < 2 * len(values) for c in shelf)


# -- flashsort -----------------------------------------------------------------------


@given(values=st.one_of(VALUES, FEW_DISTINCT), m=st.integers(1, 12))
def test_flashsort_sorts(values, m):
    t = Tracer.none()
    a = t.array("a", values)
    classes = t.table("classes", ["count", "end"], [str(k) for k in range(m)])
    flashsort.flashsort(a, classes, t)
    assert a.to_list() == sorted(values)


@given(values=st.lists(st.integers(0, 999), min_size=2, max_size=30), m=st.integers(1, 10))
def test_flashsort_permutation_puts_each_value_in_its_class_block(values, m):
    """Just before the insertion sort, the classes are in order: class numbers never fall from left to right."""
    events = trace(flashsort, {"values": values, "classes": m})
    low, high = min(values), max(values)
    current = list(values)
    for e in events:
        if e["op"] == "note" and e["text"].startswith("Every value is in its class"):
            break
        if e["op"] == "array.set":
            current[e["i"]] = e["value"]
        elif e["op"] == "array.swap":
            current[e["i"]], current[e["j"]] = current[e["j"]], current[e["i"]]
    if low != high:
        klass = [(m - 1) * (v - low) // (high - low) for v in current]
        assert klass == sorted(klass)
    assert final_array(events, "a") == sorted(values)


# -- Batcher's odd-even mergesort -----------------------------------------------------


@given(st.integers(0, 5).flatmap(lambda p: st.lists(st.integers(-100, 100), min_size=1 << p, max_size=1 << p)))
def test_odd_even_mergesort_sorts(values):
    t = Tracer.none()
    a = t.array("a", values)
    batcher_odd_even_mergesort.odd_even_mergesort(a, t)
    assert a.to_list() == sorted(values)


@pytest.mark.parametrize("n", [1, 2, 4, 8, 16])
def test_odd_even_mergesort_zero_one_principle(n):
    """A comparator network sorts everything if it sorts every sequence of zeros and ones."""
    for bits in itertools.product([0, 1], repeat=n):
        t = Tracer.none()
        a = t.array("a", list(bits))
        batcher_odd_even_mergesort.odd_even_mergesort(a, t)
        assert a.to_list() == sorted(bits)


@pytest.mark.parametrize("p", range(6))
def test_odd_even_mergesort_is_oblivious(p):
    """The same comparisons in the same order whatever the values, and as many as the formula says."""
    n = 1 << p
    sequences = [list(range(n)), list(range(n, 0, -1)), [7] * n]
    pairs = []
    for values in sequences:
        events = trace(batcher_odd_even_mergesort, {"values": values})
        pairs.append([(e["i"], e["j"]) for e in events if e["op"] == "array.compare"])
        declared = next(e["value"] for e in events if e["op"] == "var" and e["name"] == "comparators")
        assert declared == len(pairs[-1])
    assert pairs[0] == pairs[1] == pairs[2]
    expected = {1: 0, 2: 1, 4: 5, 8: 19, 16: 63, 32: 191}
    assert len(pairs[0]) == expected[n]


# -- rotated-array search --------------------------------------------------------------


@st.composite
def rotated(draw):
    values = sorted(draw(st.sets(st.integers(-500, 500), max_size=40)))
    turn = draw(st.integers(0, max(0, len(values) - 1)))
    target = draw(st.one_of(st.integers(-510, 510), st.sampled_from(values) if values else st.integers(0, 0)))
    return values[turn:] + values[:turn], target


@given(case=rotated())
def test_rotated_search_finds_or_reports_absent(case):
    values, target = case
    t = Tracer.none()
    found = rotated_array_search.rotated_search(t.array("a", values), t, target)
    if target in values:
        assert found == values.index(target)
    else:
        assert found == -1


@given(case=rotated())
def test_rotated_search_reads_logarithmically_many(case):
    values, target = case
    events = trace(rotated_array_search, {"values": values, "target": target})
    steps = sum(1 for e in events if e["op"] == "array.pointer" and e["i"] >= 0)  # one "mid" per step
    assert steps <= max(1, len(values).bit_length())


# -- peak finding ----------------------------------------------------------------------


@given(values=st.lists(st.integers(0, 20), min_size=1, max_size=40))
def test_peak_1d_is_a_peak(values):
    t = Tracer.none()
    i = peak_finding.find_peak(t.array("a", values), t)
    left = values[i - 1] if i > 0 else values[i]
    right = values[i + 1] if i + 1 < len(values) else values[i]
    assert values[i] >= left and values[i] >= right


@given(st.integers(1, 7).flatmap(lambda rows: st.integers(1, 9).flatmap(
    lambda cols: st.lists(st.lists(st.integers(0, 20), min_size=cols, max_size=cols), min_size=rows, max_size=rows))))
def test_peak_2d_is_a_peak(grid):
    t = Tracer.none()
    r, c = peak_finding.find_peak_2d(t.grid("heights", {"values": grid}), t)
    rows, cols = len(grid), len(grid[0])
    for dr, dc in ((-1, 0), (1, 0), (0, -1), (0, 1)):
        if 0 <= r + dr < rows and 0 <= c + dc < cols:
            assert grid[r][c] >= grid[r + dr][c + dc]


@given(st.integers(1, 6).flatmap(lambda rows: st.integers(1, 16).flatmap(
    lambda cols: st.lists(st.lists(st.integers(0, 50), min_size=cols, max_size=cols), min_size=rows, max_size=rows))))
def test_peak_2d_looks_at_few_columns(grid):
    """Each step reads one whole column, so at most about log2(cols) + 1 columns are scanned."""
    events = trace(peak_finding, {"heights": {"values": grid}})
    columns = [e["value"] for e in events if e["op"] == "var" and e["name"] == "column"]
    assert len(columns) <= len(grid[0]).bit_length()


# -- k-th of two sorted arrays ---------------------------------------------------------


@st.composite
def two_sorted(draw):
    a = sorted(draw(st.lists(st.integers(-100, 100), max_size=30)))
    b = sorted(draw(st.lists(st.integers(-100, 100), min_size=0 if a else 1, max_size=30)))
    k = draw(st.integers(1, len(a) + len(b)))
    return a, b, k


@given(case=two_sorted())
def test_kth_smallest_matches_merging(case):
    a, b, k = case
    t = Tracer.none()
    found = kth_of_two_sorted_arrays.kth_smallest(t.array("a", a), t.array("b", b), t, k)
    assert found == sorted(a + b)[k - 1]


@given(case=two_sorted())
def test_kth_smallest_takes_logarithmic_steps(case):
    a, b, k = case
    events = trace(kth_of_two_sorted_arrays, {"a": a, "b": b, "k": k})
    rounds = sum(1 for e in events if e["op"] == "note" and "discard" in e["text"])
    assert rounds <= 2 * k.bit_length()


def test_ordinal():
    names = [kth_of_two_sorted_arrays.ordinal(k) for k in (1, 2, 3, 4, 11, 12, 13, 21, 22, 23, 101, 111)]
    assert names == ["1st", "2nd", "3rd", "4th", "11th", "12th", "13th", "21st", "22nd", "23rd", "101st", "111th"]


# -- fractional cascading ----------------------------------------------------------------


@st.composite
def lists_and_queries(draw):
    lists = draw(st.lists(st.lists(st.integers(0, 60), min_size=1, max_size=10).map(sorted), min_size=1, max_size=6))
    queries = draw(st.lists(st.integers(-5, 65), min_size=1, max_size=4))
    return lists, queries


@given(case=lists_and_queries())
def test_fractional_cascading_matches_bisect(case):
    lists, queries = case
    found = fractional_cascading.fractional_cascading(lists, queries, Tracer.none())
    assert found == [[bisect.bisect_left(values, x) for values in lists] for x in queries]


@given(case=lists_and_queries())
def test_fractional_cascading_levels_hold_their_lists(case):
    """Each augmented list is sorted, holds its own list, and holds every second value of the one below."""
    lists, _ = case
    levels = fractional_cascading.build(lists)
    for k, level in enumerate(levels):
        assert level.values == sorted(level.values)
        assert [v for v, own in zip(level.values, level.native) if own] == lists[k]
        if k + 1 < len(levels):
            copies = [v for v, own in zip(level.values, level.native) if not own]
            assert copies == levels[k + 1].values[1::2]


@given(case=lists_and_queries())
def test_fractional_cascading_answers_table(case):
    lists, queries = case
    events = trace(fractional_cascading, {"lists": lists, "queries": queries})
    table = {}
    for e in events:
        if e["op"] == "grid.set":
            table[(e["r"], e["c"])] = e["value"]
        elif e["op"] == "grid.text":
            table[(e["r"], e["c"])] = None
    for q, x in enumerate(queries):
        for k, values in enumerate(lists):
            i = bisect.bisect_left(values, x)
            assert table[(k, q)] == (values[i] if i < len(values) else None)


# -- generators --------------------------------------------------------------------------


@pytest.mark.parametrize("topic", [
    "sorting/binary-insertion-sort", "sorting/bead-sort", "sorting/library-sort", "sorting/flashsort",
    "sorting/batcher-odd-even-mergesort", "searching/rotated-array-search", "searching/peak-finding",
    "searching/kth-of-two-sorted-arrays", "searching/fractional-cascading",
])
def test_generators_make_runnable_inputs(topic):
    modules = {
        "sorting/binary-insertion-sort": binary_insertion_sort, "sorting/bead-sort": bead_sort,
        "sorting/library-sort": library_sort, "sorting/flashsort": flashsort,
        "sorting/batcher-odd-even-mergesort": batcher_odd_even_mergesort,
        "searching/rotated-array-search": rotated_array_search, "searching/peak-finding": peak_finding,
        "searching/kth-of-two-sorted-arrays": kth_of_two_sorted_arrays,
        "searching/fractional-cascading": fractional_cascading,
    }
    for seed in range(40):
        input = GENERATORS[topic](Prng(seed))
        events = trace(modules[topic], input)
        assert 0 < len(events) < 2000
