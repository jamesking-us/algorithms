"""The suggested experiments in catalog/experiments.json: each is a small edit to a topic's Python
source that a reader makes in the browser. Every edit must still apply to the source as it is
now, and the edited program must still do something worth watching: run to the end on the
topic's first input within the browser's step limit with a trace unlike the recorded one, or,
where the experiment says so, stop with a Python error."""

import io
import json
import math
import types
from pathlib import Path

import pytest

from algoviz import Tracer

ROOT = Path(__file__).resolve().parents[3]
CATALOG = ROOT / "catalog"
TOPICS = ROOT / "impl" / "python" / "topics"

LIMIT = 20000  # the browser stops a run after this many trace lines (web/site/public/py-worker.js)
TOLERANCE = 1e-9  # numbers closer than this are the same number, as in tools/algoviz.py

EXPERIMENTS: dict[str, list[dict]] = json.loads((CATALOG / "experiments.json").read_text(encoding="utf-8"))[
    "experiments"
]
EACH = [(topic, k) for topic, items in EXPERIMENTS.items() for k in range(len(items))]
FIELDS = {"title", "find", "replace", "change", "watch"}


class TooManySteps(Exception):
    """The run wrote more trace lines than the browser allows."""


class Recording(io.StringIO):
    """Collects the trace, and stops a run that goes on too long, so an endless loop fails at once."""

    def __init__(self) -> None:
        super().__init__()
        self.lines = 0

    def write(self, text: str) -> int:
        self.lines += text.count("\n")
        if self.lines > LIMIT:
            raise TooManySteps(f"more than {LIMIT} trace lines")
        return super().write(text)


def module_name(topic: str) -> str:
    """`sorting/merge-sort` is implemented by the module `topics.sorting.merge_sort`."""
    return "topics." + topic.replace("/", ".").replace("-", "_")


def source_path(topic: str) -> Path:
    return TOPICS / (topic.replace("-", "_") + ".py")


def first_input(topic: str) -> str:
    """The id of the topic's default input."""
    meta = json.loads((CATALOG / topic / "topic.json").read_text(encoding="utf-8"))
    return meta["inputs"][0]["id"]


def events(lines: list[str]) -> list[dict]:
    """The events of a trace without its header, and without the source line each came from."""
    rows = [json.loads(line) for line in lines if line.strip()]
    return [{key: value for key, value in row.items() if key != "line"} for row in rows[1:]]


def golden(topic: str) -> list[dict]:
    path = CATALOG / topic / "golden" / f"{first_input(topic)}.jsonl"
    return events(path.read_text(encoding="utf-8").splitlines())


def run(topic: str, source: str) -> Recording:
    """Run a version of the topic's source on the topic's first input, as the browser does.

    The module gets the topic's own name, so the tracer still finds the line each event came from.
    """
    path = source_path(topic)
    module = types.ModuleType(module_name(topic))
    module.__file__ = str(path)
    exec(compile(source, str(path), "exec"), module.__dict__)
    name = first_input(topic)
    data = json.loads((CATALOG / topic / "inputs" / f"{name}.json").read_text(encoding="utf-8"))
    out = Recording()
    tracer = Tracer(out)
    tracer.header(topic, name)
    module.run(data, tracer)
    return out


def same(a, b) -> bool:
    """Are two trace values equal, allowing numbers the last bits of rounding?"""
    if isinstance(a, bool) or isinstance(b, bool):
        return a is b
    if isinstance(a, (int, float)) and isinstance(b, (int, float)):
        return math.isclose(a, b, rel_tol=TOLERANCE, abs_tol=TOLERANCE)
    if isinstance(a, dict) and isinstance(b, dict):
        return a.keys() == b.keys() and all(same(a[key], b[key]) for key in a)
    if isinstance(a, list) and isinstance(b, list):
        return len(a) == len(b) and all(same(x, y) for x, y in zip(a, b))
    return type(a) is type(b) and a == b


def test_the_file_has_the_expected_shape():
    assert EXPERIMENTS, "no experiments"
    for topic, items in EXPERIMENTS.items():
        assert 1 <= len(items) <= 3, f"{topic}: 1 to 3 experiments a topic"
        assert sum(1 for item in items if item.get("raises")) <= 1, f"{topic}: at most one may end in an error"
        assert len({item["title"] for item in items}) == len(items), f"{topic}: two experiments share a title"
        for item in items:
            assert FIELDS <= item.keys() <= FIELDS | {"raises"}, f"{topic}: {sorted(item)}"
            assert item.get("raises", True) is True, f"{topic}: raises is either true or left out"
            assert 0 < len(item["title"]) <= 50, f"{topic}: {item['title']!r} is too long for a title"
            for field in ("title", "change", "watch"):
                text = item[field]
                assert text.strip() == text and text, f"{topic}: {field} is empty or padded"
                assert "\u2014" not in text and "\u2013" not in text, f"{topic}: no dashes in {field}"


@pytest.mark.parametrize("topic", sorted(EXPERIMENTS))
def test_the_topic_exists_and_its_source_still_gives_the_recorded_trace(topic):
    assert (CATALOG / topic / "topic.json").is_file(), f"{topic} is not in the catalog"
    assert source_path(topic).is_file(), f"{topic} has no Python source"
    out = run(topic, source_path(topic).read_text(encoding="utf-8"))
    # Otherwise "the edited trace differs from the recorded one" below would prove nothing.
    assert same(events(out.getvalue().splitlines()), golden(topic))


@pytest.mark.parametrize(("topic", "k"), EACH, ids=[f"{topic}:{k}" for topic, k in EACH])
def test_the_experiment_applies_and_changes_the_run(topic, k):
    experiment = EXPERIMENTS[topic][k]
    find, replace = experiment["find"], experiment["replace"]
    source = source_path(topic).read_text(encoding="utf-8")
    assert find != replace, "the edit changes nothing"
    assert source.count(find) == 1, f"`find` occurs {source.count(find)} times in the source, not once"
    edited = source.replace(find, replace)

    if experiment.get("raises"):
        with pytest.raises(Exception) as error:
            run(topic, edited)
        # The lesson is Python's own error, not a run that only stops because it is cut off.
        assert not isinstance(error.value, TooManySteps)
        return

    out = run(topic, edited)
    lines = out.getvalue().splitlines()
    assert len(lines) < LIMIT
    assert not same(events(lines), golden(topic)), "the edited program leaves the same trace as the original"
