"""Tests for the tracer library itself: the PRNG against the shared vectors, and events."""

import io
import json

import pytest
from pathlib import Path

from algoviz import Prng, Tracer

SPEC = Path(__file__).resolve().parents[3] / "spec"


def test_prng_matches_shared_vectors():
    vectors = json.loads((SPEC / "prng-vectors.json").read_text())["vectors"]
    assert vectors
    for vector in vectors:
        seed = int(vector["seed"])
        a = Prng(seed)
        assert [str(a.next_u64()) for _ in vector["next_u64"]] == vector["next_u64"]
        b = Prng(seed)
        assert [b.next_int(100) for _ in vector["next_int_100"]] == vector["next_int_100"]
        c = Prng(seed)
        assert [c.next_double() for _ in vector["next_double"]] == vector["next_double"]
        items = list(range(10))
        Prng(seed).shuffle(items)
        assert items == vector["shuffle_0_to_9"]
        g = Prng(seed)
        assert [g.next_gaussian() for _ in vector["next_gaussian"]] == vector["next_gaussian"]


def test_fmath_matches_shared_vectors():
    from algoviz import fmath

    functions = json.loads((SPEC / "fmath-vectors.json").read_text())["functions"]
    assert set(functions) == {"exp", "log", "sin", "cos", "tanh", "sigmoid"}
    for name, cases in functions.items():
        for x, expected in cases:
            assert getattr(fmath, name)(x) == expected, (name, x)


def test_events_carry_line_numbers():
    out = io.StringIO()
    t = Tracer(out)
    a = t.array("a", [3, 1, 2])
    assert a.less(1, 0)
    a.swap(0, 1)
    assert a.to_list() == [1, 3, 2]
    events = [json.loads(line) for line in out.getvalue().splitlines()]
    assert [e["op"] for e in events] == ["array.new", "array.compare", "array.swap"]
    assert all(e["line"] > 0 for e in events)


def test_disabled_tracer_still_works():
    a = Tracer.none().array("a", [2, 1])
    a.swap(0, 1)
    assert a.to_list() == [1, 2]


def test_grid_cells_can_hold_real_numbers():
    import io
    import json

    from algoviz import Tracer

    out = io.StringIO()
    t = Tracer(out)
    g = t.grid("m", {"values": [[1, 2.5], [0, 0]], "row_labels": ["a", "b"], "col_labels": ["x", "y"]})
    assert g.get_real(0, 1) == 2.5
    g.set_real(1, 0, 1 / 3)
    assert g.real_value(1, 0) == 1 / 3
    g.set(1, 1, 4)
    assert g.get_real(1, 1) == 4.0
    events = [json.loads(line) for line in out.getvalue().splitlines()]
    sets = [e for e in events if e["op"] == "grid.set"]
    assert sets[0]["value"] == 1 / 3


def test_graph_edge_weights_can_change():
    import io
    import json

    from algoviz import Tracer

    out = io.StringIO()
    t = Tracer(out)
    g = t.graph("g", {"nodes": [{"label": "A"}, {"label": "B"}, {"label": "C"}], "edges": [[0, 1, 4], [1, 2, 2]]})
    g.set_weight(2, 1, 7)
    assert g.weight(1, 2) == 7 and g.weight(2, 1) == 7
    assert g.edges() == [(0, 1, 4), (1, 2, 7)]
    g.label_edge(0, 1, "1/4")
    g.label_edge(0, 1, None)
    events = [json.loads(line) for line in out.getvalue().splitlines()]
    assert [e["op"] for e in events[1:]] == ["graph.weight", "graph.label", "graph.label"]
    assert events[1]["weight"] == 7 and events[2]["text"] == "1/4" and events[3]["text"] is None


def test_grid_cells_can_be_cleared():
    import io
    import json

    from algoviz import Tracer

    out = io.StringIO()
    t = Tracer(out)
    g = t.grid("m", {"values": [[1, 2]]})
    g.clear(0, 1)
    assert g.value(0, 1) == 0
    last = json.loads(out.getvalue().splitlines()[-1])
    assert last["op"] == "grid.set" and last["value"] is None


def test_buckets_can_be_labelled():
    import io
    import json

    from algoviz import Tracer

    out = io.StringIO()
    t = Tracer(out)
    t.buckets("plain", 2)
    t.buckets("holes", 2, ["30", "31"])
    events = [json.loads(line) for line in out.getvalue().splitlines()]
    assert "labels" not in events[0]
    assert events[1]["labels"] == ["30", "31"]


def test_text_can_be_edited_in_place():
    out = io.StringIO()
    t = Tracer(out)
    s = t.text("s", "AB C")
    s.set(1, "X")
    s.insert(0, ">>")
    s.remove(2, 2)
    s.splice(0, 2, "ok")
    assert s.to_string() == "ok C"
    s.clear()
    assert s.size() == 0
    events = [json.loads(line) for line in out.getvalue().splitlines()]
    splices = [e for e in events if e["op"] == "text.splice"]
    assert [(e["i"], e["count"], e["text"]) for e in splices] == [
        (1, 1, "X"), (0, 0, ">>"), (2, 2, ""), (0, 2, "ok"), (0, 4, ""),
    ]


def test_symbol_stack_holds_strings():
    out = io.StringIO()
    t = Tracer(out)
    s = t.symbol_stack("operators")
    s.push("+")
    s.push("(")
    assert s.top() == "("
    assert s.pop() == "("
    assert s.size() == 1 and not s.empty()
    events = [json.loads(line) for line in out.getvalue().splitlines()]
    assert events[0] == {"op": "seq.new", "id": "operators", "kind": "stack", "of": None, "line": events[0]["line"]}
    assert [e.get("value") for e in events[1:3]] == ["+", "("]


def test_two_kinds_of_structure_cannot_share_an_id():
    t = Tracer(io.StringIO())
    t.grid("forest", {"cells": ["..", ".."]})
    with pytest.raises(ValueError, match="already used by a grid"):
        t.plot("forest", ["trees"], "generation", "cells")


def test_a_table_grows_a_row_at_a_time():
    out = io.StringIO()
    t = Tracer(out)
    log = t.table("log", [], ["txn", "page"])
    assert log.rows() == 0
    assert log.add_row("LSN 1") == 0
    log.set(0, 1, 7)
    assert (log.rows(), log.value(0, 1)) == (1, 7)
    events = [json.loads(line) for line in out.getvalue().splitlines()]
    assert events[0]["rows"] == 0 and events[0]["row_labels"] == []
    assert {k: events[1][k] for k in ("op", "id", "label")} == {"op": "grid.add_row", "id": "log", "label": "LSN 1"}
    with pytest.raises(ValueError):
        log.add_row()
    plain = t.grid("plain", {"values": [[1, 2]]})
    assert plain.add_row() == 1
    with pytest.raises(ValueError):
        plain.add_row("x")
