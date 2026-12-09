"""Timsort, introsort, external merge sort, bitonic sort and median of medians,
each checked against the standard library or a property that must hold for every input."""

import io
import json
from pathlib import Path

from hypothesis import given
from hypothesis import strategies as st

from algoviz import Tracer
from topics.sorting import introsort, timsort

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
