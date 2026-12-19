"""The events added to trace version 1 for growing graphs, chart options, plane options, sequences
of strings and labelled arrays. Every tracer library makes the same calls and must produce the
events in spec/tracer-vectors.json, so the four languages agree before any topic uses them."""

import io
import json
from pathlib import Path

import pytest

from algoviz import Tracer

SPEC = Path(__file__).resolve().parents[3] / "spec"


def record(t: Tracer) -> None:
    """The calls behind spec/tracer-vectors.json. Each library's test makes the same ones."""
    g = t.empty_graph("history", True, layout="layers")
    a = g.add_node("A")
    b = g.add_node("B", 0.5, 0.25)
    g.add_edge(a, b)
    c = g.add_node("C")
    g.add_edge(b, c, 2.5)
    g.add_edge(a, c)
    g.remove_edge(a, b)
    assert g.size() == 3
    assert g.edges() == [(1, 2, 2.5), (0, 2, 1)]
    assert list(g.neighbors(a)) == [2]

    h = t.graph("h", {"directed": False, "nodes": [{"label": "X"}, {"label": "Y"}], "edges": [[0, 1]]}, layout="layers-down")
    h.remove_edge(1, 0)
    assert h.edges() == []

    chart = t.plot("chart", ["cost", "queue"], "step", "size", log_y=True, y_range=(1, 1000), steps=["queue"])
    chart.add("queue", 1, 4)
    chart.reference("budget", 250.5)
    chart.reference("budget", None)

    plane = t.plane("region", {"x_min": 0, "x_max": 1, "y_min": 0, "y_max": 1})
    plane.set_field(2, 2, lambda x, y: x + y, lo=0, hi=4)
    plane.path("box", [(0.25, 0.25), (0.75, 0.25), (0.75, 0.75)], state="tree", fill=True)

    q = t.symbol_queue("ready")
    q.push("P1")
    q.push("P2")
    assert q.pop() == "P1"
    words = t.symbol_list("words")
    words.append("cat")
    jobs = t.symbol_priority_queue("jobs")
    jobs.push("b", 2)
    jobs.push("a", 2)
    jobs.push("c", 1)
    assert jobs.pop() == "c"
    assert jobs.pop() == "a"

    counts = t.labelled_array("counts", [3, 0, 2], ["a", "b", "c"])
    counts.swap(0, 2)


def canonical(value):
    """Key order kept, numbers compared as numbers."""
    if isinstance(value, bool) or value is None or isinstance(value, str):
        return value
    if isinstance(value, (int, float)):
        return float(value)
    if isinstance(value, list):
        return [canonical(item) for item in value]
    return [(key, canonical(item)) for key, item in value.items()]


def test_new_events_match_the_shared_vectors():
    out = io.StringIO()
    record(Tracer(out))
    events = [json.loads(line) for line in out.getvalue().splitlines()]
    assert all(event.pop("line") > 0 for event in events)
    expected = json.loads((SPEC / "tracer-vectors.json").read_text())["events"]
    assert [canonical(e) for e in events] == [canonical(e) for e in expected]


def test_existing_calls_are_unchanged():
    out = io.StringIO()
    t = Tracer(out)
    t.array("a", [1, 2])
    t.graph("g", {"nodes": [{"label": "A"}], "edges": []})
    t.plot("p", ["s"], None, None)
    plane = t.plane("q", {"x_min": 0, "x_max": 1, "y_min": 0, "y_max": 1})
    plane.set_field(2, 2, lambda x, y: x)
    plane.path("l", [(0, 0), (1, 1)])
    keys = [list(json.loads(line)) for line in out.getvalue().splitlines()]
    assert keys == [
        ["op", "id", "values", "line"],
        ["op", "id", "directed", "nodes", "edges", "line"],
        ["op", "id", "series", "x_label", "y_label", "line"],
        ["op", "id", "x_min", "x_max", "y_min", "y_max", "x_label", "y_label", "line"],
        ["op", "id", "cols", "rows", "values", "relief", "line"],
        ["op", "id", "name", "points", "closed", "state", "line"],
    ]


def test_misuse_is_refused():
    t = Tracer.none()
    with pytest.raises(ValueError):
        t.labelled_array("a", [1, 2], ["x"])
    with pytest.raises(ValueError):
        t.plot("p", ["s"], steps=["t"])
    g = t.empty_graph("g", False)
    g.add_node("A")
    with pytest.raises(ValueError):
        g.remove_edge(0, 0)
