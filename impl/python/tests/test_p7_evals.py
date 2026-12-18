"""Evaluation, observability and safety mechanisms for agents (pass@k, Elo, span trees, retries, the
lethal trifecta, shrinking and the rest), each checked against an independent model or against the
invariants that define it."""

import io
import itertools
import json
import math
import operator
import re
from collections import Counter
from pathlib import Path

from hypothesis import assume, given, settings
from hypothesis import strategies as st

from algoviz import Prng, Tracer
from topics.agents import (
    elo_rating,
    hash_chain_audit_log,
    judge_agreement,
    lethal_trifecta,
    model_cascade,
    mutation_testing,
    pass_at_k,
    property_based_shrinking,
    retry_with_backoff,
    secret_scanning,
    time_horizon,
    trace_tree,
)


def events(run, input: dict) -> list[dict]:
    """Run a topic with a recording tracer and return its events."""
    out = io.StringIO()
    run(json.loads(json.dumps(input)), Tracer(out))
    return [json.loads(line) for line in out.getvalue().splitlines()]


# -- pass@k and pass^k -------------------------------------------------------------------


@given(st.lists(st.integers(0, 100), min_size=1, max_size=12), st.integers(1, 8), st.integers(0, 10**6))
def test_pass_curves_match_any_and_all(rates, attempts, seed):
    t = Tracer.none()
    grid = t.table("attempts", [str(i) for i in range(len(rates))], [str(j) for j in range(attempts)])
    outcomes = pass_at_k.noisy_attempts(rates, attempts, Prng(seed), grid)
    at_least_one, every_time = pass_at_k.pass_curves(grid, t)
    for k in range(1, attempts + 1):
        assert at_least_one[k - 1] == sum(1 for row in outcomes if any(row[:k]))
        assert every_time[k - 1] == sum(1 for row in outcomes if all(row[:k]))
    assert at_least_one == sorted(at_least_one)  # one can only climb
    assert every_time == sorted(every_time, reverse=True)  # the other can only fall
    assert every_time[0] == at_least_one[0]  # at k = 1 both are the plain pass rate
    assert all(every <= some for every, some in zip(every_time, at_least_one))


def test_pass_at_k_certain_tasks_never_change():
    t = Tracer.none()
    grid = t.table("attempts", ["a", "b", "c"], ["1", "2", "3", "4"])
    pass_at_k.noisy_attempts([100, 0, 100], 4, Prng(3), grid)
    assert pass_at_k.pass_curves(grid, t) == ([2, 2, 2, 2], [2, 2, 2, 2])


# -- Elo ratings -------------------------------------------------------------------------


def reference_elo(count: int, games: list[list[int]], k: float) -> list[float]:
    """Elo as the formula is usually written, with the standard library's power function."""
    ratings = [1500.0] * count
    for winner, loser in games:
        expected = 1 / (1 + math.pow(10, (ratings[loser] - ratings[winner]) / 400))
        ratings[winner] += k * (1 - expected)
        ratings[loser] -= k * (1 - expected)
    return ratings


games_strategy = st.integers(2, 6).flatmap(
    lambda n: st.tuples(
        st.just(n),
        st.lists(st.tuples(st.integers(0, n - 1), st.integers(0, n - 1)).filter(lambda g: g[0] != g[1]), max_size=40),
        st.sampled_from([8, 16, 32, 64]),
    )
)


@given(games_strategy)
def test_elo_matches_the_textbook_formula(case):
    count, games, k = case
    t = Tracer.none()
    names = [chr(65 + i) for i in range(count)]
    table = t.table("ratings", names, ["rating", "wins", "losses"])
    chart = t.plot("chart", names)
    ratings = elo_rating.rate(names, [list(g) for g in games], float(k), table, chart, t)
    expected = reference_elo(count, games, k)
    assert all(abs(a - b) < 1e-6 for a, b in zip(ratings, expected))
    assert abs(sum(ratings) - 1500.0 * count) < 1e-6  # points only change hands
    for model in range(count):
        assert table.value(model, 1) == sum(1 for g in games if g[0] == model)
        assert table.value(model, 2) == sum(1 for g in games if g[1] == model)


def test_elo_expected_scores():
    assert elo_rating.expected_score(1500.0, 1500.0) == 0.5
    assert abs(elo_rating.expected_score(1900.0, 1500.0) - 10 / 11) < 1e-12  # 400 points: ten to one
    assert abs(elo_rating.expected_score(1400.0, 1600.0) + elo_rating.expected_score(1600.0, 1400.0) - 1) < 1e-12


@given(st.lists(st.integers(1000, 2000), min_size=2, max_size=6), st.integers(0, 40), st.integers(0, 10**6))
def test_elo_drawn_games_are_between_two_different_models(strengths, rounds, seed):
    games = elo_rating.drawn_games(strengths, rounds, Prng(seed))
    assert len(games) == rounds
    assert all(0 <= w < len(strengths) and 0 <= l < len(strengths) and w != l for w, l in games)


def test_elo_an_upset_moves_more_than_an_expected_win():
    table_events = events(elo_rating.run, {"models": ["A", "B"], "k": 32, "games": [[0, 1], [0, 1], [0, 1], [1, 0]]})
    notes = [e["text"] for e in table_events if e["op"] == "note"]
    assert any(note.startswith("Upset") for note in notes)


# -- traces and spans --------------------------------------------------------------------


def reference_spans(records: list[dict]) -> dict[int, tuple[int, int, int]]:
    """Time, self time and subtree tokens of every span, straight from the definitions: self time by
    counting the milliseconds of the span that no child covers."""
    ids = {r["id"] for r in records}
    result = {}
    for r in records:
        children = [c for c in records if c["parent"] == r["id"]]
        covered = set()
        for c in children:
            covered.update(range(max(c["start"], r["start"]), min(c["end"], r["end"])))
        tokens = 0
        stack = [r]
        while stack:
            span = stack.pop()
            tokens += span["tokens"]
            stack.extend(c for c in records if c["parent"] == span["id"])
        result[r["id"]] = (r["end"] - r["start"], r["end"] - r["start"] - len(covered), tokens)
    assert len(ids) == len(records)
    return result


@st.composite
def span_trees(draw):
    count = draw(st.integers(1, 10))
    spans = [{"id": 1, "parent": 0, "name": "run", "start": 0, "end": draw(st.integers(1, 300)), "tokens": 0}]
    for number in range(2, count + 1):
        parent = spans[draw(st.integers(0, len(spans) - 1))]
        start = draw(st.integers(parent["start"], parent["end"]))
        end = draw(st.integers(start, parent["end"]))
        spans.append({"id": number, "parent": parent["id"], "name": "s", "start": start, "end": end,
                      "tokens": draw(st.integers(0, 500))})
    if count > 2 and draw(st.booleans()):
        del spans[draw(st.integers(1, count - 1))]
    return draw(st.permutations(spans))


@given(span_trees())
def test_trace_tree_matches_the_definitions(records):
    t = Tracer.none()
    nodes = t.nodes("trace", "tree")
    table = t.table("spans", [str(r["id"]) for r in records], ["start", "end", "time", "self time", "tokens", "all"])
    roots = trace_tree.assemble(records, nodes, table, t)
    expected = reference_spans(records)
    ids = {r["id"] for r in records}
    assert [root.id for root in roots] == [r["id"] for r in records if r["parent"] not in ids]
    seen = []

    def visit(span):
        seen.append(span.id)
        assert (span.time, span.self_time, span.all_tokens) == expected[span.id]
        assert [c.start for c in span.children] == sorted(c.start for c in span.children)
        for child in span.children:
            assert child.parent_id == span.id
            visit(child)

    for root in roots:
        trace_tree.measure(root, table)
        visit(root)
    assert sorted(seen) == sorted(ids)  # every span is in exactly one tree
    path = trace_tree.slowest_path(roots[0], table)
    assert path[0] is roots[0]
    for parent, child in itertools.pairwise(path):
        assert child in parent.children and child.time == max(c.time for c in parent.children)
    last = path[-1]
    assert not last.children or max(c.time for c in last.children) < last.self_time


def test_trace_tree_overlapping_children_are_not_counted_twice():
    records = [
        {"id": 1, "parent": 0, "name": "turn", "start": 0, "end": 100, "tokens": 5},
        {"id": 2, "parent": 1, "name": "a", "start": 10, "end": 60, "tokens": 1},
        {"id": 3, "parent": 1, "name": "b", "start": 40, "end": 90, "tokens": 2},
    ]
    t = Tracer.none()
    table = t.table("spans", ["1", "2", "3"], ["start", "end", "time", "self time", "tokens", "all"])
    root = trace_tree.assemble(records, t.nodes("trace", "tree"), table, t)[0]
    trace_tree.measure(root, table)
    assert (root.time, root.self_time, root.all_tokens) == (100, 20, 8)


# -- retry with backoff ------------------------------------------------------------------


def reference_retries(arrivals, capacity, steps, strategy, base, limit, seed):
    """The same service, driven from a calendar of who calls when instead of a scan of every client."""
    prng = Prng(seed)
    calendar = {}
    for client, step in enumerate(arrivals):
        calendar.setdefault(step, []).append(client)
    served_at = [-1] * len(arrivals)
    failures = [0] * len(arrivals)
    wasted = 0
    loads = []
    for step in range(steps):
        callers = sorted(calendar.get(step, []))
        loads.append(len(callers))
        for position, client in enumerate(callers):
            if position < capacity:
                served_at[client] = step
                continue
            wasted += 1
            failures[client] += 1
            if strategy == "immediate":
                delay = 1
            elif strategy == "fixed":
                delay = base
            else:
                window = min(limit, base * 2 ** (failures[client] - 1))
                delay = window if strategy == "exponential" else 1 + prng.next_int(window)
            calendar.setdefault(step + delay, []).append(client)
    return served_at, wasted, loads


retry_strategy = st.tuples(
    st.lists(st.integers(0, 8), min_size=1, max_size=14), st.integers(1, 4), st.integers(1, 30),
    st.sampled_from(["immediate", "fixed", "exponential", "jitter"]), st.integers(1, 3), st.integers(0, 12),
    st.integers(0, 10**6),
)


@given(retry_strategy)
def test_retries_match_the_calendar_model(case):
    arrivals, capacity, steps, strategy, base, extra, seed = case
    limit = base + extra
    t = Tracer.none()
    timeline = t.table("calls", [str(c) for c in range(len(arrivals))], [str(s) for s in range(steps)])
    chart = t.plot("load", ["calls", "capacity"])
    served_at, wasted = retry_with_backoff.simulate(arrivals, capacity, steps, strategy, base, limit, Prng(seed),
                                                    timeline, chart, t)
    expected_served, expected_wasted, loads = reference_retries(arrivals, capacity, steps, strategy, base, limit, seed)
    assert (served_at, wasted) == (expected_served, expected_wasted)
    for step in range(steps):
        assert sum(1 for s in served_at if s == step) <= capacity  # the rate limit holds in every step
        assert sum(1 for c in range(len(arrivals)) if timeline.value(c, step) > 0) == loads[step]


@given(st.integers(1, 40), st.integers(1, 4), st.integers(4, 40), st.integers(0, 10**6))
def test_retry_waits_stay_inside_the_window(rejections, base, limit, seed):
    prng = Prng(seed)
    window = retry_with_backoff.wait_steps("exponential", rejections, base, limit, prng)
    assert window == min(limit, base * 2 ** (rejections - 1))
    assert 1 <= retry_with_backoff.wait_steps("jitter", rejections, base, limit, prng) <= window
    assert retry_with_backoff.wait_steps("fixed", rejections, base, limit, prng) == base
    assert retry_with_backoff.wait_steps("immediate", rejections, base, limit, prng) == 1


def test_retry_the_herd_returns_together_without_jitter():
    herd = {"arrivals": [0] * 8, "capacity": 2, "steps": 20, "strategy": "exponential", "base": 2, "limit": 8, "seed": 1}
    loads = [e["y"] for e in events(retry_with_backoff.run, herd) if e["op"] == "plot.add" and e["series"] == "calls"]
    assert [load for load in loads if load > 0] == [8, 6, 4, 2]  # the same crowd, thinned by two each time


# -- lethal trifecta ---------------------------------------------------------------------

TOOLS = [{"name": "inbox", "gives": "private"}, {"name": "web", "gives": "untrusted"},
         {"name": "send", "gives": "external"}, {"name": "clock", "gives": "none"}]


def reference_monitor(contexts, tools, steps):
    """The same rule with sets of words instead of bits."""
    label = {tool["name"]: tool["gives"] for tool in tools}
    holds = {context["name"]: set() for context in contexts}
    allowed_tools = {context["name"]: set(context["tools"]) for context in contexts}
    verdicts = []
    for step in steps:
        by, to, tool = step["by"], step["to"], step["tool"]
        if tool != "reply" and tool not in allowed_tools[by]:
            verdicts.append("refused")
            continue
        after = {name: set(flags) for name, flags in holds.items()}
        if tool == "reply":
            after[to] |= holds[by] - {"external"}
        elif label[tool] == "external":
            after[by].add("external")
        elif label[tool] != "none":
            after[to].add(label[tool])
        if any(len(flags) == 3 for flags in after.values()):
            verdicts.append("blocked")
            continue
        holds = after
        verdicts.append("allowed")
    return verdicts, holds


@st.composite
def sessions(draw):
    names = ["lead", "worker", "held"][: draw(st.integers(1, 3))]
    tool_names = [tool["name"] for tool in TOOLS]
    contexts = [{"name": name, "tools": draw(st.lists(st.sampled_from(tool_names), unique=True))} for name in names]
    steps = []
    for _ in range(draw(st.integers(0, 12))):
        by = draw(st.sampled_from(names))
        to = draw(st.sampled_from(names))
        tool = draw(st.sampled_from(tool_names + ["reply"]))
        if tool == "reply" and to == by:
            tool = "clock"
        steps.append({"by": by, "tool": tool, "to": to})
    return contexts, steps


@given(sessions())
def test_trifecta_monitor_matches_the_set_model(case):
    contexts, steps = case
    t = Tracer.none()
    gives = {tool["name"]: lethal_trifecta.BIT[tool["gives"]] for tool in TOOLS}
    graph = t.graph("data flow", lethal_trifecta.session_graph(contexts, steps, gives))
    table = t.table("flags", [c["name"] for c in contexts], ["private data", "untrusted content", "sends out"])
    verdicts, flags = lethal_trifecta.monitor(contexts, TOOLS, steps, graph, table, t)
    expected_verdicts, holds = reference_monitor(contexts, TOOLS, steps)
    assert verdicts == expected_verdicts
    words = ["private", "untrusted", "external"]
    for j, context in enumerate(contexts):
        assert {words[b] for b in range(3) if flags[j] & (1 << b)} == holds[context["name"]]
        assert flags[j] != lethal_trifecta.ALL  # the invariant the monitor exists for


def test_trifecta_quarantine_keeps_the_lead_clean():
    inputs = Path(__file__).resolve().parents[3] / "catalog" / "agents" / "lethal-trifecta" / "inputs"

    def notes(name):
        session = json.loads((inputs / f"{name}.json").read_text(encoding="utf-8"))
        return [e["text"] for e in events(lethal_trifecta.run, session) if e["op"] == "note"]

    assert any("Step 3 is blocked" in note for note in notes("injection"))
    assert not any("blocked" in note for note in notes("quarantined-reader"))
    assert any("Step 5 is blocked" in note for note in notes("leaky-worker"))
    assert notes("two-of-three") == ["Every step was allowed: no context ever held all three"]


# -- property-based testing and shrinking ------------------------------------------------


def all_lists(max_length: int, max_value: int):
    """Every list of 1 to max_length numbers from 0 to max_value."""
    level = [[]]
    for _ in range(max_length):
        level = [xs + [x] for xs in level for x in range(max_value + 1)]
        yield from level


def test_shrinking_properties_fail_exactly_where_the_bugs_are():
    for xs in all_lists(4, 3):
        assert property_based_shrinking.holds("largest", xs) == (max(xs[:-1] or xs) >= xs[-1])
        assert property_based_shrinking.holds("sum", xs) == (sum(xs[:3]) == sum(xs[-3:]))
        assert property_based_shrinking.holds("sort", xs) == (len(set(xs)) == len(xs))
        assert property_based_shrinking.sort_dropping_repeats(xs) == sorted(set(xs))


@settings(deadline=None)
@given(st.sampled_from(["largest", "sum", "sort"]), st.integers(1, 7), st.integers(0, 40), st.integers(1, 12),
       st.integers(0, 10**6))
def test_shrinking_ends_at_a_failing_local_minimum(function, max_length, max_value, tests, seed):
    search = property_based_shrinking.Search(function, max_length, Tracer.none())
    failing = search.generate(tests, max_length, max_value, Prng(seed))
    if failing is None:
        assert search.tried == tests
        return
    assert not property_based_shrinking.holds(function, failing)
    smallest = search.shrink(list(failing))
    assert not property_based_shrinking.holds(function, smallest)  # still a counterexample
    assert len(smallest) <= len(failing) and sum(smallest) <= sum(failing)
    for i in range(len(smallest)):  # and no single step makes it smaller while it keeps failing
        if len(smallest) > 1:
            assert property_based_shrinking.holds(function, smallest[:i] + smallest[i + 1:])
        if smallest[i] > 0:
            assert property_based_shrinking.holds(function, smallest[:i] + [smallest[i] // 2] + smallest[i + 1:])


def test_shrinking_finds_the_textbook_counterexamples():
    for function, expected in [("largest", [[0, 1]]), ("sum", [[0, 0, 0, 1], [1, 0, 0, 0]])]:
        for seed in range(20):
            search = property_based_shrinking.Search(function, 6, Tracer.none())
            failing = search.generate(50, 6, 15, Prng(seed))
            assert failing is not None and search.shrink(failing) in expected


# -- judge agreement ---------------------------------------------------------------------


def reference_kappa(human: list[int], judge: list[int]) -> tuple[float, float, float | None]:
    """Cohen's kappa from the label frequencies, as the definition reads."""
    n = len(human)
    observed = sum(1 for h, j in zip(human, judge) if h == j) / n
    expected = sum((human.count(label) / n) * (judge.count(label) / n) for label in (0, 1))
    return observed, expected, None if expected == 1 else (observed - expected) / (1 - expected)


labels_strategy = st.integers(1, 30).flatmap(
    lambda n: st.tuples(st.lists(st.integers(0, 1), min_size=n, max_size=n),
                        st.lists(st.integers(0, 1), min_size=n, max_size=n)))


@given(labels_strategy)
def test_kappa_matches_the_definition(case):
    human, judge = case
    t = Tracer.none()
    labels = t.table("labels", ["human", "judge"], [str(i) for i in range(len(human))])
    for i in range(len(human)):
        labels.set(0, i, human[i])
        labels.set(1, i, judge[i])
    counts = judge_agreement.confusion(labels, t.table("m", ["p", "f"], ["p", "f"]))
    assert counts[0][0] == sum(1 for h, j in zip(human, judge) if h == 1 and j == 1)
    assert counts[0][1] == sum(1 for h, j in zip(human, judge) if h == 1 and j == 0)
    assert counts[1][0] == sum(1 for h, j in zip(human, judge) if h == 0 and j == 1)
    assert counts[1][1] == sum(1 for h, j in zip(human, judge) if h == 0 and j == 0)
    observed, expected, kappa = judge_agreement.agreement(counts)
    reference = reference_kappa(human, judge)
    assert abs(observed - reference[0]) < 1e-12 and abs(expected - reference[1]) < 1e-12
    if reference[2] is None:
        assert kappa == 0.0
    else:
        assert abs(kappa - reference[2]) < 1e-9
        assert -1.0 - 1e-9 <= kappa <= 1.0 + 1e-9
    if human == judge and 0 < sum(human) < len(human):
        assert abs(kappa - 1.0) < 1e-12  # perfect agreement on mixed labels


def test_kappa_high_agreement_can_mean_nothing():
    human = [1] * 18 + [0] * 2
    judge = [1] * 20
    observed, _, kappa = judge_agreement.agreement([[18, 0], [2, 0]])
    assert observed == 0.9 and kappa == 0.0
    assert judge_agreement.biased_judge(human, 0, 100, Prng(1)) == judge
    assert judge_agreement.biased_judge(human, 0, 0, Prng(1)) == human


# -- time horizon ------------------------------------------------------------------------


def newton_logistic(xs: list[float], passed: list[int]) -> tuple[float, float]:
    """The maximum-likelihood bias and slope by Newton's method, on centred xs."""
    bias = slope = 0.0
    for _ in range(60):
        g0 = g1 = h00 = h01 = h11 = 0.0
        for x, y in zip(xs, passed):
            p = 1 / (1 + math.exp(-(bias + slope * x)))
            g0 += p - y
            g1 += (p - y) * x
            h00 += p * (1 - p)
            h01 += p * (1 - p) * x
            h11 += p * (1 - p) * x * x
        det = h00 * h11 - h01 * h01
        bias -= (h11 * g0 - h01 * g1) / det
        slope -= (h00 * g1 - h01 * g0) / det
    return bias, slope


def fit_untraced(tasks):
    t = Tracer.none()
    plane = t.plane("tasks", {"x_min": 0, "x_max": 9, "y_min": 0, "y_max": 1})
    xs = [time_horizon.doublings(float(minutes)) for minutes, _ in tasks]
    passed = [outcome for _, outcome in tasks]
    return xs, passed, time_horizon.fit("s", "target", xs, passed, plane, t.plot("loss", ["s"]))


def test_time_horizon_agrees_with_newtons_method():
    lengths = [1, 2, 2, 4, 4, 8, 8, 15, 15, 30, 30, 60, 60, 120, 120, 240, 240, 480]
    for outcomes in ([1, 1, 1, 1, 1, 1, 0, 0, 1, 0, 0, 0, 0, 0, 0, 0, 0, 0],
                     [1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 0, 1, 0, 1, 0, 0, 0, 1],
                     [1, 0, 1, 1, 0, 1, 0, 1, 1, 0, 1, 0, 0, 1, 0, 0, 1, 0]):
        xs, passed, (centre, bias, slope) = fit_untraced(list(zip(lengths, outcomes)))
        best_bias, best_slope = newton_logistic([x - centre for x in xs], passed)
        gradient_descent = time_horizon.horizon(centre, bias, slope)
        newton = centre - best_bias / best_slope
        assert abs(gradient_descent - newton) < 0.1  # within a tenth of a doubling after 300 steps
        loss = time_horizon.log_loss(xs, passed, centre, bias, slope)
        assert loss >= time_horizon.log_loss(xs, passed, centre, best_bias, best_slope) - 1e-12


@given(st.lists(st.tuples(st.integers(1, 480), st.integers(0, 1)), min_size=2, max_size=20))
@settings(deadline=None, max_examples=30)
def test_time_horizon_gradient_descent_never_raises_the_loss(tasks):
    # A fixed step only guarantees descent while it is at most 1 / L, where L = max(1, variance) / 4
    # bounds the curvature of the loss. Task lengths spread wider than that can overshoot.
    logs = [time_horizon.doublings(float(minutes)) for minutes, _ in tasks]
    mean = sum(logs) / len(logs)
    assume(sum((x - mean) ** 2 for x in logs) / len(logs) <= 4.0 / time_horizon.RATE)
    xs, passed, (centre, bias, slope) = fit_untraced(tasks)
    start = time_horizon.log_loss(xs, passed, centre, 0.0, 0.0)
    assert time_horizon.log_loss(xs, passed, centre, bias, slope) <= start + 1e-12
    crossing = time_horizon.horizon(centre, bias, slope)
    if crossing is not None:  # at the horizon the fitted chance is one half
        assert abs(bias + slope * (crossing - centre)) < 1e-6


def test_time_horizon_log_scale():
    assert abs(time_horizon.doublings(8.0) - 3.0) < 1e-12
    assert all(abs(time_horizon.doublings(float(m)) - math.log2(m)) < 1e-12 for m in range(1, 500))


# -- model cascade -----------------------------------------------------------------------


@given(st.lists(st.integers(0, 100), min_size=1, max_size=20), st.booleans(), st.integers(0, 10**6),
       st.lists(st.integers(0, 100), min_size=1, max_size=8, unique=True).map(sorted), st.integers(1, 3),
       st.integers(1, 40), st.integers(50, 100))
def test_cascade_sweep_matches_a_direct_count(difficulties, overconfident, seed, thresholds, cheap, costly, accuracy):
    t = Tracer.none()
    n = len(difficulties)
    requests = t.table("requests", ["d", "c", "cheap", "costly"], [str(r) for r in range(n)])
    model_cascade.stand_in_models(difficulties, overconfident, accuracy, Prng(seed), requests)
    confidence = [requests.value(1, r) for r in range(n)]
    cheap_right = [requests.value(2, r) for r in range(n)]
    costly_right = [requests.value(3, r) for r in range(n)]
    assert all(0 <= c <= 99 for c in confidence)
    if overconfident:
        assert all(c >= 75 for c in confidence)
    else:
        assert all(abs(c - (100 - d)) <= 10 or c in (0, 99) for c, d in zip(confidence, difficulties))
    results = model_cascade.sweep(requests, thresholds, cheap, costly, t.table("sweep", [], ["e", "c", "ok"]),
                                  t.plot("chart", ["cascade", "straight line"]), t)
    for threshold, (escalated, cost, correct) in zip(thresholds, results):
        up = [c < threshold for c in confidence]
        assert escalated == sum(up)
        assert cost == n * cheap + sum(up) * costly
        assert correct == sum(costly_right[r] if up[r] else cheap_right[r] for r in range(n))
    costs = [cost for _, cost, _ in results]
    assert costs == sorted(costs)  # a higher threshold never costs less


# -- hash chain --------------------------------------------------------------------------


@given(st.text(alphabet=st.characters(min_codepoint=32, max_codepoint=126), max_size=40))
def test_fnv1a_matches_the_published_algorithm(text):
    h = 0x811C9DC5
    for byte in text.encode("ascii"):
        h = ((h ^ byte) * 0x01000193) & 0xFFFFFFFF
    assert hash_chain_audit_log.fnv1a(text) == h
    folded = hash_chain_audit_log.fold16(h)
    assert folded == (h >> 16) ^ (h & 0xFFFF)
    assert hash_chain_audit_log.hex4(folded) == f"{folded:04x}"


def test_fnv1a_known_values():
    assert hash_chain_audit_log.fnv1a("") == 0x811C9DC5
    assert hash_chain_audit_log.fnv1a("a") == 0xE40C292C
    assert hash_chain_audit_log.fnv1a("foobar") == 0xBF9CF968


record_strategy = st.lists(st.text(alphabet="abcdefgh 123", min_size=1, max_size=10), min_size=1, max_size=10)


@given(record_strategy, st.data())
def test_hash_chain_verification_finds_where_the_chain_breaks(records, data):
    t = Tracer.none()
    log = hash_chain_audit_log.AuditLog(t)
    head = 0
    for content in records:
        head = log.append(content)
    assert log.verify(t) == len(records)
    for row in range(len(records)):  # every record points at the one before
        assert log.previous[row] == (log.hash[row - 1] if row else 0)
    row = data.draw(st.integers(0, len(records) - 1))
    rehash = data.draw(st.integers(0, len(records)))
    content = data.draw(st.text(alphabet="xyz", min_size=1, max_size=6))
    before = list(log.hash)
    log.tamper(row, content, rehash)
    # The stand-in hash has only 16 bits, so now and then a changed record hashes to what it did before.
    # Leave those cases out: they are the collisions the lesson warns about, not a fault in the walk.
    assume(hash_chain_audit_log.record_hash(log.previous[row], content) != before[row])
    assume(all(log.hash[r] != before[r] for r in range(row, min(row + rehash, len(records)))))
    good = log.verify(t)
    if row + rehash >= len(records):  # rewritten to the end: only the head hash kept elsewhere can tell
        assert good == len(records) and log.hash[-1] != head
    elif rehash == 0:  # the record no longer matches its own hash
        assert good == row
    else:  # the break shows where the rewriting stopped
        assert good == row + rehash - 1


# -- secret scanning ---------------------------------------------------------------------


@given(st.text(alphabet=st.characters(min_codepoint=33, max_codepoint=126), min_size=1, max_size=60))
def test_entropy_matches_the_definition(token):
    counts = Counter(token)
    expected = -sum(c / len(token) * math.log2(c / len(token)) for c in counts.values())
    assert abs(secret_scanning.entropy(token) - expected) < 1e-9
    assert secret_scanning.distinct(token) == len(counts)
    assert secret_scanning.entropy(token) <= math.log2(len(counts)) + 1e-9  # at most log2 of the alphabet used


@given(st.text(alphabet="abc12 =:,;\"'()[]{}<>\t/_-", max_size=60))
def test_tokens_match_a_regular_expression(line):
    expected = [(m.start(), m.end()) for m in re.finditer(r"[^ \t=:,;\"'()\[\]{}<>]+", line)]
    assert secret_scanning.tokens(line) == expected


def test_secret_scanning_flags_keys_and_passes_words():
    scanner = secret_scanning.Scanner("x", ["key_live_"], 16, 3.8, Tracer.none())
    assert scanner.judge("key_live_EXAMPLEaaaaaaaaaaa", 1.0) == "prefix"
    random_key = "Zx81QmP4rT0vK7yLs2NdW9cHbE6uJg3A"
    assert scanner.judge(random_key, secret_scanning.entropy(random_key)) == "entropy"
    word = "internationalization"
    assert scanner.judge(word, secret_scanning.entropy(word)) == "pass"
    scanner.scan_line(1, 'x = "' + random_key + '" and ' + word)
    assert scanner.flagged == [random_key]


# -- mutation testing --------------------------------------------------------------------

SHIPPING = [["free", "total", ">=", "50"], ["fee", "free", "?", "0", "5"], ["due", "total", "+", "fee"]]


OPERATORS = {"+": operator.add, "-": operator.sub, "*": operator.mul, "<": operator.lt, "<=": operator.le,
             ">": operator.gt, ">=": operator.ge, "==": operator.eq, "!=": operator.ne}


def reference_evaluate(program: list[list[str]], names: list[str], args: list[int]) -> int:
    """The same little language, evaluated with Python's own operators."""
    values = dict(zip(names, args))

    def value(text: str) -> int:
        return values[text] if text in values else int(text)

    for line in program:
        if line[2] == "?":
            values[line[0]] = value(line[3]) if value(line[1]) else value(line[4])
        else:
            values[line[0]] = int(OPERATORS[line[2]](value(line[1]), value(line[3])))
    return values[program[-1][0]]


def test_mutation_evaluate_agrees_with_pythons_operators():
    from fuzzing import GENERATORS

    prng = Prng(11)
    for _ in range(200):
        case = GENERATORS["agents/mutation-testing"](prng)
        for a in range(-2, 11, 3):
            for b in range(-2, 11, 4):
                expected = reference_evaluate(case["program"], case["inputs"], [a, b])
                assert mutation_testing.evaluate(case["program"], case["inputs"], [a, b]) == expected
        for at, column, text in mutation_testing.mutations(case["program"]):
            assert case["program"][at][column] != text  # every mutant differs from the original in one place


def test_mutation_score_of_the_weak_and_the_strong_suite():
    def score(tests):
        t = Tracer.none()
        code = t.table("program", ["1", "2", "3"], ["result", "left", "op", "right", "else"])
        results = t.table("mutants", [], [str(k) for k in range(len(tests))] + ["verdict"])
        program = [list(line) for line in SHIPPING]
        outcome = mutation_testing.mutation_score(program, ["total"], tests, code, results, t)
        assert program == SHIPPING  # every mutant is undone
        return outcome

    weak = [{"args": [10], "expect": 15}, {"args": [100], "expect": 100}]
    assert score(weak) == (6, 9)
    assert score(weak + [{"args": [50], "expect": 50}]) == (8, 9)
    assert score(weak + [{"args": [50], "expect": 50}, {"args": [49], "expect": 54}]) == (9, 9)


def test_mutation_score_matches_a_brute_force_count():
    from fuzzing import GENERATORS

    prng = Prng(5)
    for _ in range(100):
        case = GENERATORS["agents/mutation-testing"](prng)
        program, names, tests = case["program"], case["inputs"], case["tests"]
        if mutation_testing.first_failure(program, names, tests) >= 0:
            continue
        killed = 0
        for at, column, text in mutation_testing.mutations(program):
            mutant = [list(line) for line in program]
            mutant[at][column] = text
            if any(mutation_testing.evaluate(mutant, names, test["args"]) != test["expect"] for test in tests):
                killed += 1
        t = Tracer.none()
        code = t.table("program", [str(i) for i in range(len(program))], ["result", "left", "op", "right", "else"])
        results = t.table("mutants", [], [str(k) for k in range(len(tests))] + ["verdict"])
        assert mutation_testing.mutation_score(program, names, tests, code, results, t) == (
            killed, len(mutation_testing.mutations(program)))


# -- the fuzz generators -----------------------------------------------------------------


def test_random_inputs_from_the_fuzzers_run():
    """The fuzz generators produce inputs every topic accepts."""
    from fuzzing import GENERATORS

    for topic in ["pass-at-k", "elo-rating", "trace-tree", "retry-with-backoff", "lethal-trifecta",
                  "property-based-shrinking", "judge-agreement", "time-horizon", "model-cascade",
                  "hash-chain-audit-log", "secret-scanning", "mutation-testing"]:
        generate = GENERATORS[f"agents/{topic}"]
        module = __import__(f"topics.agents.{topic.replace('-', '_')}", fromlist=["run"])
        prng = Prng(7)
        for _ in range(40):
            module.run(json.loads(json.dumps(generate(prng))), Tracer.none())
