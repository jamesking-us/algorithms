"""Timsort, introsort, external merge sort, bitonic sort and median of medians,
each checked against the standard library or a property that must hold for every input."""

import io
import itertools
import json
from pathlib import Path

import pytest
from hypothesis import given
from hypothesis import strategies as st

from algoviz import Tracer
from topics.searching import median_of_medians, quickselect
from topics.sorting import bitonic_sort, external_merge_sort, introsort, timsort

CATALOG = Path(__file__).resolve().parents[3] / "catalog"

VALUES = st.lists(st.integers(-1000, 1000), max_size=80)
# Lists with long stretches already in order, and many equal values: what Timsort is built for.
RUNS = st.lists(st.lists(st.integers(0, 12), max_size=20).map(sorted), max_size=6).map(
    lambda runs: [value for i, run in enumerate(runs) for value in (run if i % 2 == 0 else run[::-1])]
)


def catalog_input(topic: str, name: str) -> dict:
    return json.loads((CATALOG / topic / "inputs" / f"{name}.json").read_text(encoding="utf-8"))


def events(module, data: dict) -> list[dict]:
    """The trace events of one run of a topic."""
    out = io.StringIO()
    module.run(data, Tracer(out))
    return [json.loads(line) for line in out.getvalue().splitlines()]


def notes(module, data: dict) -> list[str]:
    return [event["text"] for event in events(module, data) if event["op"] == "note"]


def variable(module, data: dict, name: str) -> list:
    """Every value a named variable took, in order."""
    return [event["value"] for event in events(module, data) if event["op"] == "var" and event["name"] == name]


def deepest_call(trace: list[dict]) -> int:
    depth = deepest = 0
    for event in trace:
        if event["op"] == "call":
            depth += 1
            deepest = max(deepest, depth)
        elif event["op"] == "return":
            depth -= 1
    return deepest


# -- Timsort ---------------------------------------------------------------------------


class Tagged:
    """A key with a tag that takes no part in comparisons, to see whether equal keys keep their order."""

    def __init__(self, key: int, tag: int) -> None:
        self.key = key
        self.tag = tag

    def __lt__(self, other: "Tagged") -> bool:
        return self.key < other.key


@given(values=st.one_of(VALUES, RUNS), min_run=st.integers(1, 9))
def test_timsort_sorts_like_builtin(values, min_run):
    t = Tracer.none()
    a = t.array("a", values)
    timsort.timsort(a, t, min_run)
    assert a.to_list() == sorted(values)


@given(keys=st.one_of(st.lists(st.integers(0, 6), max_size=80), RUNS), min_run=st.integers(1, 9))
def test_timsort_is_stable(keys, min_run):
    t = Tracer.none()
    a = t.array("a", [Tagged(key, tag) for tag, key in enumerate(keys)])
    timsort.timsort(a, t, min_run)
    result = [(item.key, item.tag) for item in a.to_list()]
    assert result == sorted(result)  # by key, and within a key in the original order


@given(values=st.lists(st.integers(-1000, 1000), min_size=1, max_size=80).map(sorted), min_run=st.integers(1, 9))
def test_timsort_on_sorted_input_makes_one_run_and_n_minus_1_comparisons(values, min_run):
    trace = events(timsort, {"values": values, "min_run": min_run})
    assert sum(event["op"] == "array.compare" for event in trace) == len(values) - 1
    assert [event["value"] for event in trace if event["op"] == "var"] == [str(len(values))]


def test_timsort_catalog_inputs_show_what_their_titles_say():
    lengths = variable(timsort, catalog_input("sorting/timsort", "natural-runs-20"), "run lengths")
    assert lengths == ["9", "9, 6", "9, 6, 5", "9, 11", "20"]

    falling = notes(timsort, catalog_input("sorting/timsort", "falling-run-20"))
    assert falling[0] == "Positions 0 to 8 fall strictly: reverse them to make a rising run"

    random = catalog_input("sorting/timsort", "random-16")
    extended = [note for note in notes(timsort, random) if "extend the run" in note]
    assert len(extended) == 4  # every run of the four

    # Three runs of 5, 4 and 6: the merge is of the two below the top, which stays where it is.
    middle = variable(timsort, catalog_input("sorting/timsort", "middle-merge-19"), "run lengths")
    assert middle[:4] == ["5", "5, 4", "5, 4, 6", "9, 6"]


# -- introsort -------------------------------------------------------------------------

LONG_VALUES = st.lists(st.integers(-1000, 1000), max_size=200)
MOSTLY_EQUAL = st.lists(st.sampled_from([5, 5, 5, 5, 5, 5, 5, 5, 1, 9]), min_size=20, max_size=200)


@given(values=st.one_of(LONG_VALUES, MOSTLY_EQUAL, RUNS))
def test_introsort_sorts_like_builtin(values):
    t = Tracer.none()
    a = t.array("a", values)
    introsort.introsort(a, t)
    assert a.to_list() == sorted(values)


@given(values=st.one_of(LONG_VALUES, MOSTLY_EQUAL))
def test_introsort_never_recurses_past_its_limit(values):
    trace = events(introsort, {"values": values})
    limit = 2 * introsort.floor_log2(len(values))
    # Calls are at depths 0 to limit, and heapsort, which takes over there, is a loop.
    assert deepest_call(trace) <= limit + 1
    assert all(event["args"]["depth"] <= limit for event in trace if event["op"] == "call")


@given(st.integers(0, 10_000))
def test_floor_log2(n):
    assert introsort.floor_log2(n) == max(n, 1).bit_length() - 1


def test_introsort_killer_input_makes_heapsort_take_over():
    for name, takeover in [("killer-24", "positions 16 to 23"), ("few-unique-24", "positions 16 to 21")]:
        switch = notes(introsort, catalog_input("sorting/introsort", name))
        assert len(switch) == 1 and switch[0].startswith("Depth 8 is the limit") and switch[0].endswith(takeover)
    for name in ["random-16", "sorted-16"]:
        assert notes(introsort, catalog_input("sorting/introsort", name)) == []


def test_introsort_all_equal_values_reach_the_limit():
    """A two-way partition splits equal values as badly as it can; the depth limit is what bounds the damage."""
    assert len(notes(introsort, {"values": [7] * 40})) == 1


# -- external merge sort ---------------------------------------------------------------

MEMORY_AND_FAN_IN = st.integers(3, 9).flatmap(lambda memory: st.tuples(st.just(memory), st.integers(2, memory - 1)))


def expected_passes(n: int, memory: int, fan_in: int) -> int:
    """One pass to make ceil(n / memory) runs, then one for every division of their number by the fan-in."""
    runs = -(-n // memory)
    passes = 1
    while runs > 1:
        runs = -(-runs // fan_in)
        passes += 1
    return passes


@given(values=st.one_of(VALUES, RUNS), shape=MEMORY_AND_FAN_IN)
def test_external_merge_sort_sorts_and_counts_its_passes(values, shape):
    memory, fan_in = shape
    sorter = external_merge_sort.ExternalMergeSort(Tracer.none(), values, memory, fan_in)
    result = sorter.disks[sorter.sort()]
    assert result.to_list() == sorted(values)
    assert sorter.passes == expected_passes(len(values), memory, fan_in)
    # Every pass reads every value once and writes it once.
    assert sorter.reads == len(values) * sorter.passes
    assert sorter.writes == len(values) * sorter.passes


@given(keys=st.lists(st.integers(0, 5), max_size=60), shape=MEMORY_AND_FAN_IN)
def test_external_merge_sort_is_stable(keys, shape):
    memory, fan_in = shape
    items = [Tagged(key, tag) for tag, key in enumerate(keys)]
    sorter = external_merge_sort.ExternalMergeSort(Tracer.none(), items, memory, fan_in)
    result = [(item.key, item.tag) for item in sorter.disks[sorter.sort()].to_list()]
    assert result == sorted(result)


@given(values=st.lists(st.integers(0, 99), max_size=40), shape=MEMORY_AND_FAN_IN)
def test_external_merge_sort_never_holds_more_than_memory_allows(values, shape):
    """Between its read from a disk and its write to a disk a value is in memory: count how many are."""
    memory, fan_in = shape
    held = 0
    for event in events(external_merge_sort, {"values": values, "memory": memory, "fan_in": fan_in}):
        if event["op"] == "array.get" and event["id"].startswith("disk"):
            held += 1
        elif event["op"] == "array.set" and event["id"].startswith("disk"):
            held -= 1
        assert 0 <= held <= memory
    assert held == 0


def test_external_merge_sort_catalog_inputs_take_the_passes_their_titles_say():
    expected = {
        "four-way-24": (2, "48 read, 48 written"),
        "two-way-24": (3, "72 read, 72 written"),
        "small-memory-20": (3, "60 read, 60 written"),
        "sorted-24": (2, "48 read, 48 written"),
    }
    for name, (passes, io) in expected.items():
        data = catalog_input("sorting/external-merge-sort", name)
        assert variable(external_merge_sort, data, "passes")[-1] == passes
        assert variable(external_merge_sort, data, "disk I/O")[-1] == io


# -- bitonic sort ----------------------------------------------------------------------

POWER_OF_TWO_VALUES = st.integers(0, 6).flatmap(
    lambda k: st.lists(st.integers(-1000, 1000), min_size=1 << k, max_size=1 << k)
)


def comparisons(values: list[int]) -> list[tuple[int, int]]:
    """The pairs of positions bitonic sort compares, in order."""
    trace = events(bitonic_sort, {"values": values})
    return [(event["i"], event["j"]) for event in trace if event["op"] == "array.compare"]


@given(values=POWER_OF_TWO_VALUES)
def test_bitonic_sort_sorts_like_builtin(values):
    t = Tracer.none()
    a = t.array("a", values)
    bitonic_sort.bitonic_sort(a, t)
    assert a.to_list() == sorted(values)


@pytest.mark.parametrize("n", [2, 4, 8, 16])
def test_bitonic_sort_sorts_every_sequence_of_zeros_and_ones(n):
    """By the zero-one principle this proves the network sorts every input of the size."""
    for bits in itertools.product([0, 1], repeat=n):
        t = Tracer.none()
        a = t.array("a", list(bits))
        bitonic_sort.bitonic_sort(a, t)
        assert a.to_list() == sorted(bits)


@given(values=POWER_OF_TWO_VALUES)
def test_bitonic_sort_makes_the_same_comparisons_whatever_the_values(values):
    n = len(values)
    log = n.bit_length() - 1
    made = comparisons(values)
    assert made == comparisons(list(range(n)))  # the same pairs in the same order as for sorted input
    assert len(made) == n * log * (log + 1) // 4
    assert variable(bitonic_sort, {"values": values}, "comparators") == [len(made)]


@pytest.mark.parametrize("n", [2, 4, 8, 16, 32, 64])
def test_bitonic_sort_layers_touch_each_position_once(n):
    """The network is log n (log n + 1) / 2 layers of n / 2 comparators on disjoint positions, so it can run in parallel."""
    made = comparisons(list(range(n)))
    log = n.bit_length() - 1
    busy_until = [0] * n  # the layer after the last one that uses each position
    for i, j in made:
        layer = max(busy_until[i], busy_until[j])
        busy_until[i] = busy_until[j] = layer + 1
    assert max(busy_until) == log * (log + 1) // 2


def test_bitonic_sort_catalog_inputs_of_one_size_differ_only_in_their_swaps():
    counts = {}
    for name in ["random-8", "sorted-8", "reversed-8"]:
        trace = events(bitonic_sort, catalog_input("sorting/bitonic-sort", name))
        counts[name] = (
            sum(event["op"] == "array.compare" for event in trace),
            sum(event["op"] == "array.swap" for event in trace),
        )
    assert counts == {"random-8": (24, 11), "sorted-8": (24, 10), "reversed-8": (24, 14)}


# -- Median of medians -----------------------------------------------------------------

NONEMPTY_VALUES = st.lists(st.integers(-1000, 1000), min_size=1, max_size=80)
# More than five groups of five, so that finding the median of the medians takes a pivot of its own.
MANY_GROUPS = st.lists(st.integers(0, 60), min_size=26, max_size=120)
# Shapes that defeat simpler pivot rules: in order, in reverse order, all equal, two values, up then down.
HARD_SHAPES = {
    "sorted": lambda n: list(range(n)),
    "reversed": lambda n: list(range(n, 0, -1)),
    "equal": lambda n: [7] * n,
    "two values": lambda n: [i % 2 for i in range(n)],
    "organ pipe": lambda n: list(range(n // 2)) + list(range(n - n // 2, 0, -1)),
}


def count(module, data: dict, op: str) -> int:
    """How many events of one kind a run emits, without parsing them: some of these runs are long."""
    out = io.StringIO()
    module.run(data, Tracer(out))
    return out.getvalue().count(f'"{op}"')


def splits(data: dict) -> list[tuple[int, int, int]]:
    """(smaller, size, larger) of every partition, read from the notes."""
    found = []
    for text in notes(median_of_medians, data):
        words = text.split()  # "Pivot 46: 7 of the 15 values are smaller and 7 are larger"
        found.append((int(words[2]), int(words[5]), int(words[-3])))
    return found


@given(values=st.one_of(NONEMPTY_VALUES, MANY_GROUPS, st.lists(st.integers(0, 3), min_size=1, max_size=80)))
def test_median_of_medians_agrees_with_sorting_for_every_k(values):
    expected = sorted(values)
    for k in range(len(values)):
        t = Tracer.none()
        a = t.array("a", values)
        assert median_of_medians.median_of_medians(a, t, k) == expected[k]
        after = a.to_list()
        assert sorted(after) == expected
        assert after[k] == expected[k]


@given(values=st.one_of(NONEMPTY_VALUES, MANY_GROUPS), data=st.data())
def test_median_of_medians_pivot_leaves_at_most_seven_tenths_on_a_side(values, data):
    k = data.draw(st.integers(0, len(values) - 1))
    for smaller, size, larger in splits({"values": values, "k": k}):
        assert smaller <= 7 * size / 10 + 2
        assert larger <= 7 * size / 10 + 2


@pytest.mark.parametrize("shape", sorted(HARD_SHAPES))
@pytest.mark.parametrize("n", [30, 100, 300])
def test_median_of_medians_is_linear_on_inputs_that_are_bad_for_other_pivots(shape, n):
    """T(n) <= T(n/5) + T(7n/10) + 4n comparisons gives at most 40n; a pivot rule that can fail would pass that."""
    values = HARD_SHAPES[shape](n)
    for k in [0, n // 2, n - 1]:
        assert count(median_of_medians, {"values": values, "k": k}, "array.compare") <= 40 * n


@given(values=st.one_of(NONEMPTY_VALUES, MANY_GROUPS), data=st.data())
def test_median_of_medians_marks_final_only_what_is_in_its_final_position(values, data):
    k = data.draw(st.integers(0, len(values) - 1))
    now = list(values)
    marks = {}
    for event in events(median_of_medians, {"values": values, "k": k}):
        if event["op"] == "array.swap":
            now[event["i"]], now[event["j"]] = now[event["j"]], now[event["i"]]
        elif event["op"] == "array.mark":
            marks[event["i"]] = event["state"]
    expected = sorted(values)
    for i, state in marks.items():
        assert state in ("idle", "done", "path")
        if state != "idle":
            assert now[i] == expected[i]
    assert marks[k] == "path"


def test_median_of_medians_catalog_inputs_show_what_the_lesson_says():
    topic = "searching/median-of-medians"
    assert splits(catalog_input(topic, "three-groups-15")) == [(7, 15, 7), (2, 7, 4)]
    # 25 distinct values: three medians are no larger than the pivot, each with two smaller values in its group,
    # so at least 8 values are smaller, and at least 8 larger in the same way. This input reaches that limit.
    assert splits(catalog_input(topic, "median-25")) == [(8, 25, 16), (7, 16, 8), (2, 7, 4)]
    assert splits(catalog_input(topic, "few-unique-16")) == [(6, 16, 5)]


def test_median_of_medians_against_quickselect_on_the_catalog_inputs():
    topic = "searching/median-of-medians"
    worst = catalog_input(topic, "minimum-sorted-12")
    assert worst == catalog_input("searching/quickselect", "minimum-sorted-12")
    assert count(median_of_medians, worst, "array.compare") == 44
    assert count(quickselect, worst, "array.compare") == 66
    others = {name: catalog_input(topic, name) for name in ["three-groups-15", "median-25", "few-unique-16"]}
    assert {name: count(median_of_medians, data, "array.compare") for name, data in others.items()} == {
        "three-groups-15": 73,
        "median-25": 155,
        "few-unique-16": 49,
    }
    assert {name: count(quickselect, data, "array.compare") for name, data in others.items()} == {
        "three-groups-15": 23,
        "median-25": 46,
        "few-unique-16": 47,
    }


def test_median_of_medians_counts_quoted_in_the_lesson_for_larger_inputs():
    smallest_of_sorted = {"values": list(range(1000)), "k": 0}
    assert count(median_of_medians, smallest_of_sorted, "array.compare") == 8048
    # Quickselect makes n (n - 1) / 2 comparisons on this shape, 499,500 for n = 1000; checked here for n = 200.
    assert count(quickselect, {"values": list(range(200)), "k": 0}, "array.compare") == 200 * 199 // 2
    assert count(median_of_medians, {"values": [7] * 300, "k": 150}, "array.compare") == 1037
    assert deepest_call(events(median_of_medians, smallest_of_sorted)) == 9
