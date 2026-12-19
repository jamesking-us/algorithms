"""SSA construction, register allocation, interval analysis, symbolic execution, taint tracking, e-graphs,
Datalog evaluation and LR parsing, each checked against an independent reference: a definition applied
by brute force, a concrete run of the program, or an exhaustive search."""

import functools
import io
import itertools
import json
import operator
import re
from fractions import Fraction
from pathlib import Path

from hypothesis import given
from hypothesis import strategies as st

from algoviz import Prng, Tracer
from fuzzing.p9_compilers import (GRAMMARS, call_graph_and_rules, control_flow_graph, expression_and_rules,
                                  function_with_branches, grammar_and_input, program_with_array,
                                  program_with_sources_and_sinks, sentence, straight_line_code)
from topics.developer_tools import (abstract_interpretation, datalog_evaluation, e_graph, register_allocation,
                                    ssa_construction, symbolic_execution, taint_tracking)
from topics.strings import lr_parsing

CATALOG = Path(__file__).resolve().parents[3] / "catalog"
COMPARISONS = {"<": operator.lt, "<=": operator.le, ">": operator.gt, ">=": operator.ge, "==": operator.eq,
               "!=": operator.ne}

seeds = st.integers(min_value=0, max_value=2**63)


def preset(topic: str, name: str) -> dict:
    return json.loads((CATALOG / topic / "inputs" / f"{name}.json").read_text())


def recorded(run, data: dict) -> list[dict]:
    """The events a topic records for an input."""
    out = io.StringIO()
    run(data, Tracer(out))
    return [json.loads(line) for line in out.getvalue().splitlines()]


def notes(events: list[dict]) -> list[str]:
    return [event["text"] for event in events if event["op"] == "note"]


def variables(events: list[dict]) -> dict:
    """The last value of each variable shown beside the picture."""
    return {event["name"]: event["value"] for event in events if event["op"] == "var"}


def names_read(tokens: list[str]) -> list[str]:
    """The variables among the tokens of an expression, in order."""
    return [token for token in tokens
            if token[0].islower() and not token.endswith("(") and token not in ("if", "return")]


# -- SSA construction ------------------------------------------------------------------------


def build_ssa(data: dict) -> ssa_construction.SsaBuilder:
    t = Tracer.none()
    builder = ssa_construction.SsaBuilder(t.graph("cfg", data["cfg"]), data["blocks"], t)
    builder.build()
    return builder


def dominators_by_definition(n: int, edges: list[list[int]]) -> list[set[int]]:
    """d dominates b when taking d out of the graph cuts b off from the entry."""
    dominators = [set() for _ in range(n)]
    for d in range(n):
        reached = set() if d == 0 else {0}
        stack = list(reached)
        while stack:
            u = stack.pop()
            for a, b in edges:
                if a == u and b != d and b not in reached:
                    reached.add(b)
                    stack.append(b)
        for b in range(n):
            if b not in reached:
                dominators[b].add(d)
    return dominators


def frontiers_by_definition(n: int, edges: list[list[int]], dominators: list[set[int]]) -> list[set[int]]:
    """y is in the frontier of b when b dominates a predecessor of y but does not strictly dominate y."""
    return [{y for p, y in edges if b in dominators[p] and (b == y or b not in dominators[y])} for b in range(n)]


@given(seeds)
def test_ssa_dominators_and_frontiers_match_their_definitions(seed):
    data = control_flow_graph(Prng(seed))
    builder = build_ssa(data)
    n, edges = len(data["blocks"]), data["cfg"]["edges"]
    dominators = dominators_by_definition(n, edges)
    assert [{d for d in range(n) if builder.dom[b] >> d & 1} for b in range(n)] == dominators
    for b in range(1, n):
        strict = dominators[b] - {b}
        assert builder.idom[b] in strict
        assert strict <= dominators[builder.idom[b]]  # every other dominator of b is further from it
    frontiers = frontiers_by_definition(n, edges, dominators)
    assert [{y for y in range(n) if builder.frontier[b] >> y & 1} for b in range(n)] == frontiers


@given(seeds)
def test_ssa_phis_stand_exactly_on_the_iterated_dominance_frontier(seed):
    data = control_flow_graph(Prng(seed))
    builder = build_ssa(data)
    n, edges = len(data["blocks"]), data["cfg"]["edges"]
    frontiers = frontiers_by_definition(n, edges, dominators_by_definition(n, edges))
    expected = set()
    for name in builder.variables:
        assigning = {b for b in range(n) if any(s.get("def") == name for s in data["blocks"][b])}
        joins: set[int] = set()
        while True:
            more = set().union(*[frontiers[b] for b in assigning | joins]) if assigning else set()
            if more <= joins:
                break
            joins |= more
        expected |= {(b, name) for b in joins}
    placed = [(b, builder.variables[phi.variable]) for b in range(n) for phi in builder.phis[b]]
    assert len(placed) == len(set(placed))
    assert set(placed) == expected
    for b in range(n):
        for phi in builder.phis[b]:
            assert len(phi.arguments) == sum(1 for _, v in edges if v == b)


SSA_NAME = re.compile(r"[a-z]\d+")


@given(seeds, seeds)
def test_ssa_names_are_assigned_once_and_every_use_sees_the_definition_that_reaches_it(seed, walk_seed):
    data = control_flow_graph(Prng(seed))
    builder = build_ssa(data)
    n, edges = len(data["blocks"]), data["cfg"]["edges"]
    targets = [phi.target for b in range(n) for phi in builder.phis[b]]
    for b in range(n):
        for k, statement in enumerate(data["blocks"][b]):
            if "def" in statement:
                targets.append(builder.renamed[b][k].split(" = ")[0])
    assert len(targets) == len(set(targets))

    # Walk a path through the graph, running the original code and the SSA form side by side. A
    # "value" is the place that produced it, so two names hold the same value only if the same
    # assignment reaches both.
    walk = Prng(walk_seed)
    original = {name: ("entry", name) for name in builder.variables}
    ssa = {f"{name}0": ("entry", name) for name in builder.variables}
    b, came_from = 0, -1
    for _ in range(40):
        arriving = {}
        for phi in builder.phis[b]:
            position = [u for u, v in edges if v == b].index(came_from)
            arriving[phi.target] = ssa[phi.arguments[position]]
        ssa.update(arriving)  # all phis of a block read their arguments before any is assigned
        for phi in builder.phis[b]:
            assert ssa[phi.target] == original[builder.variables[phi.variable]]
        for k, statement in enumerate(data["blocks"][b]):
            text = builder.renamed[b][k]
            right = text.split(" = ")[1] if "def" in statement else text
            reads = SSA_NAME.findall(right)
            assert [name[0] for name in reads] == names_read(statement["expr"])
            for name in reads:
                assert ssa[name] == original[name[0]]
            if "def" in statement:
                original[statement["def"]] = (b, k)
                ssa[text.split(" = ")[0]] = (b, k)
        following = [v for u, v in edges if u == b]
        if not following:
            break
        b, came_from = following[walk.next_int(len(following))], b


def test_ssa_presets_need_the_phis_their_titles_promise():
    def phis(name):
        builder = build_ssa(preset("developer-tools/ssa-construction", name))
        return sorted((builder.graph.label(b), builder.variables[phi.variable])
                      for b in range(builder.n) for phi in builder.phis[b])

    assert phis("straight-line") == []
    assert phis("branch-and-join") == [("B4", "x")]
    assert phis("loop") == [("B2", "i"), ("B2", "s")]
    assert phis("branch-in-loop") == [("B2", "i"), ("B2", "s"), ("B5", "s")]


# -- register allocation ---------------------------------------------------------------------


def allocate(data: dict):
    t = Tracer.none()
    allocator = register_allocation.Allocator(data["code"], data["registers"], t)
    allocator.liveness()
    allocator.intervals()
    scan = allocator.linear_scan()
    spec = allocator.interference()
    coloured = allocator.colour(t.graph("interference", spec))
    return allocator, scan, spec, coloured


def live_after(code: list[dict], line: int, name: str) -> bool:
    """Whether a later statement reads the temporary before any statement writes it again."""
    for statement in code[line + 1:]:
        if name in names_read(statement["expr"]):
            return True
        if statement.get("def") == name:
            return False
    return False


def fewest_spills(count: int, edges: set[frozenset], k: int) -> int:
    """The smallest number of temporaries that must go to memory, by trying every assignment."""
    best = count
    for choice in itertools.product(range(-1, k), repeat=count):
        if all(choice[u] == -1 or choice[u] != choice[v] for u, v in map(sorted, edges)):
            best = min(best, choice.count(-1))
    return best


@given(seeds)
def test_register_liveness_and_interference_match_their_definitions(seed):
    data = straight_line_code(Prng(seed))
    code = data["code"]
    allocator, _, spec, _ = allocate(data)
    for line in range(len(code)):
        for v, name in enumerate(allocator.names):
            assert bool(allocator.live_out[line] >> v & 1) == live_after(code, line, name)
    expected = set()
    for line, statement in enumerate(code):
        for name in allocator.names:
            if "def" in statement and name != statement["def"] and live_after(code, line, name):
                expected.add(frozenset((allocator.names.index(statement["def"]), allocator.names.index(name))))
    assert {frozenset(edge) for edge in spec["edges"]} == expected
    assert len(spec["edges"]) == len(expected)


@given(seeds)
def test_register_linear_scan_never_shares_a_register_and_spills_only_when_it_must(seed):
    data = straight_line_code(Prng(seed))
    code, k = data["code"], data["registers"]
    allocator, scan, _, _ = allocate(data)
    mentions = {name: [line for line, s in enumerate(code) if name in names_read(s["expr"]) or s.get("def") == name]
                for name in allocator.names}
    first = [mentions[name][0] for name in allocator.names]
    last = [mentions[name][-1] for name in allocator.names]
    count = len(allocator.names)
    assert all(-1 <= register < k for register in scan)
    for u in range(count):
        for v in range(count):
            if first[u] < first[v] < last[u] and scan[u] != -1:
                assert scan[u] != scan[v]  # v starts while u still holds its register
    # The most intervals open at once, counted where each interval starts.
    crowd = max(1 + sum(1 for u in range(count) if first[u] < first[v] < last[u]) for v in range(count))
    assert (scan.count(-1) == 0) == (crowd <= k)
    assert scan.count(-1) >= crowd - k


@given(seeds)
def test_register_colouring_is_valid_and_spills_no_fewer_than_the_best_possible(seed):
    data = straight_line_code(Prng(seed))
    code, k = data["code"], data["registers"]
    allocator, scan, spec, coloured = allocate(data)
    edges = {frozenset(edge) for edge in spec["edges"]}
    assert all(-1 <= register < k for register in coloured)
    for u, v in map(sorted, edges):
        assert coloured[u] == -1 or coloured[u] != coloured[v]
    best = fewest_spills(len(allocator.names), edges, k)
    assert coloured.count(-1) >= best
    targets = [statement["def"] for statement in code if "def" in statement]
    if len(targets) == len(set(targets)):
        # Every temporary is assigned once, so each is live over one stretch of lines and the graph
        # is an interval graph: removing temporaries with fewer than k neighbours never gets stuck
        # when k registers are enough, and the intervals of linear scan have no gaps to waste.
        assert (coloured.count(-1) == 0) == (best == 0)
        assert (scan.count(-1) == 0) == (best == 0)


def test_register_presets_spill_what_their_titles_say():
    def spills(name):
        _, scan, _, coloured = allocate(preset("developer-tools/register-allocation", name))
        return scan.count(-1), coloured.count(-1)

    assert spills("fits") == (0, 0)
    assert spills("one-spill") == (1, 1)
    assert spills("gap-in-an-interval") == (1, 0)
    scan, coloured = spills("one-register")
    assert scan >= 2 and coloured >= 2


# -- abstract interpretation -----------------------------------------------------------------


def analyse(data: dict):
    """Run the analysis as the topic does. Returns it, whether it finished, and the verdict on each access."""
    t = Tracer.none()
    analysis = abstract_interpretation.IntervalAnalysis(t.graph("cfg", data["cfg"]), data, t)
    if not analysis.analyse():
        return analysis, False, []
    if data["widening"]:
        analysis.check()
        analysis.narrowing_pass()
    return analysis, True, analysis.check()


def concrete_runs(data: dict, start: int) -> tuple[list[tuple[int, dict]], list[tuple[int, int, int]]]:
    """Run the program on numbers, with every variable holding `start` on entry. Returns the state
    on each entry to a block, and (block, statement, index) for each array access performed."""
    def value(token: str, env: dict) -> int:
        return env[token] if token[0].islower() else int(token)

    names = {s.get("def", s.get("index")) for block in data["blocks"] for s in block}
    names |= {token for block in data["blocks"] for s in block for token in s.get("expr", []) if token[0].islower()}
    names |= {guard[0] for guard in data["guards"] if guard}
    entries, accesses = [], []
    stack = [(0, {name: start for name in names}, 0)]
    while stack:
        b, env, steps = stack.pop()
        entries.append((b, env))
        env = dict(env)
        for k, statement in enumerate(data["blocks"][b]):
            if "index" in statement:
                accesses.append((b, k, env[statement["index"]]))
                continue
            tokens = statement["expr"]
            result = value(tokens[0], env)
            if len(tokens) == 3:
                result += value(tokens[2], env) if tokens[1] == "+" else -value(tokens[2], env)
            env[statement["def"]] = result
        assert steps < 200, "the generated loops all end"
        for (u, v), guard in zip(data["cfg"]["edges"], data["guards"]):
            if u == b and (not guard or COMPARISONS[guard[1]](env[guard[0]], guard[2])):
                stack.append((v, env, steps + 1))
    return entries, accesses


def accesses_in_order(data: dict) -> list[tuple[int, int]]:
    return [(b, k) for b, block in enumerate(data["blocks"]) for k, s in enumerate(block) if "index" in s]


@given(seeds, st.integers(-3, 15))
def test_interval_analysis_covers_every_concrete_run(seed, start):
    data = program_with_array(Prng(seed))
    analysis, finished, verdicts = analyse(data)
    if not finished:
        assert analysis.visits == data["max_visits"]
        return
    entries, accesses = concrete_runs(data, start)
    for b, env in entries:
        assert analysis.into[b] is not None
        for v, name in enumerate(analysis.variables):
            assert analysis.into[b][2 * v] <= env[name] <= analysis.into[b][2 * v + 1]
    verdict = dict(zip(accesses_in_order(data), verdicts))
    for b, k, index in accesses:
        assert verdict[(b, k)] != "unreached"
        if not 0 <= index < data["length"]:
            assert verdict[(b, k)] == "alarm"  # a real out-of-bounds access is never called safe


@given(seeds)
def test_interval_analysis_with_widening_ends_quickly_and_proves_no_more_than_the_exact_one(seed):
    data = program_with_array(Prng(seed))
    exact, finished, exact_verdicts = analyse(dict(data, widening=False, max_visits=10_000))
    assert finished
    widened, finished, verdicts = analyse(dict(data, widening=True, max_visits=40))
    assert finished
    for b in range(exact.n):
        if exact.into[b] is None:
            continue
        assert widened.into[b] is not None
        for c in range(0, len(exact.into[b]), 2):
            assert widened.into[b][c] <= exact.into[b][c] and exact.into[b][c + 1] <= widened.into[b][c + 1]
    for with_widening, without in zip(verdicts, exact_verdicts):
        assert with_widening != "safe" or without in ("safe", "unreached")


def test_interval_presets_prove_and_report_what_their_titles_say():
    topic = "developer-tools/abstract-interpretation"
    bounded, _, verdicts = analyse(preset(topic, "bounded-loop"))
    assert bounded.visits == 6 and verdicts == ["safe"]
    slow, finished, verdicts = analyse(preset(topic, "no-widening"))
    assert finished and slow.visits > 3 * bounded.visits and verdicts == ["safe"]
    assert preset(topic, "no-widening")["cfg"] == preset(topic, "bounded-loop")["cfg"]

    events = recorded(abstract_interpretation.run, preset(topic, "narrowing-recovers"))
    assert sum("may be anywhere in [10, ∞]" in note for note in notes(events)) == 1  # before narrowing only
    assert "2 of 2 accesses proved in bounds, 0 reported" in notes(events)[-1]

    data = preset(topic, "off-by-one")
    _, _, verdicts = analyse(data)
    assert verdicts == ["alarm"]
    _, accesses = concrete_runs(data, 0)
    assert any(index >= data["length"] for _, _, index in accesses)  # the alarm is a real bug


# -- symbolic execution ----------------------------------------------------------------------


class Stop(Exception):
    """A concrete run has ended early, at fail() or at the loop limit."""


def run_concretely(data: dict, point: tuple[int, ...]) -> str:
    """How the function ends on real inputs: "ok", "BUG" at fail(), or "cut" at the loop limit."""
    env = dict(zip(data["inputs"], point))
    unrolled = 0

    def value(token: str) -> int:
        return env[token] if token[0].islower() else int(token)

    def block(statements: list[dict]) -> None:
        nonlocal unrolled
        for statement in statements:
            if "def" in statement:
                tokens = statement["expr"]
                env[statement["def"]] = (value(tokens[0]) if len(tokens) == 1 else
                                         {"+": operator.add, "-": operator.sub, "*": operator.mul}[tokens[1]](
                                             value(tokens[0]), value(tokens[2])))
            elif "if" in statement:
                left, comparison, right = statement["if"]
                block(statement["then"] if COMPARISONS[comparison](value(left), value(right))
                      else statement.get("else", []))
            elif "while" in statement:
                left, comparison, right = statement["while"]
                while COMPARISONS[comparison](value(left), value(right)):
                    if unrolled == data["unroll"]:
                        raise Stop("cut")
                    unrolled += 1
                    block(statement["do"])
            else:
                raise Stop("BUG")

    try:
        block(data["body"])
    except Stop as stop:
        return str(stop)
    return "ok"


def explore(data: dict) -> symbolic_execution.Explorer:
    explorer = symbolic_execution.Explorer(data, Tracer.none())
    explorer.run()
    return explorer


def satisfies(constraint, point: tuple[int, ...]) -> bool:
    left = constraint.left[-1] + sum(c * x for c, x in zip(constraint.left, point))
    right = constraint.right[-1] + sum(c * x for c, x in zip(constraint.right, point))
    return COMPARISONS[constraint.comparison](left, right)


@given(seeds)
def test_symbolic_paths_split_the_inputs_and_each_ends_as_a_real_run_does(seed):
    data = function_with_branches(Prng(seed))
    explorer = explore(data)
    lo, hi = data["domain"]
    for point in itertools.product(range(lo, hi + 1), repeat=len(data["inputs"])):
        taking = [outcome for outcome, condition in explorer.outcomes if all(satisfies(c, point) for c in condition)]
        assert taking == [run_concretely(data, point)]  # exactly one path, with the same ending
    for outcome, condition in explorer.outcomes:  # no path is kept that no input takes
        assert any(all(satisfies(c, point) for c in condition)
                   for point in itertools.product(range(lo, hi + 1), repeat=len(data["inputs"])))
    assert len(explorer.failures) == sum(1 for outcome, _ in explorer.outcomes if outcome == "BUG")
    for model in explorer.failures:
        assert run_concretely(data, tuple(model)) == "BUG"


def test_symbolic_presets_find_the_bug_prune_and_cut():
    topic = "developer-tools/symbolic-execution"
    data = preset(topic, "nested-conditions")
    lo, hi = data["domain"]
    failing = [point for point in itertools.product(range(lo, hi + 1), repeat=2) if run_concretely(data, point) == "BUG"]
    assert len(failing) == 2 and (hi - lo + 1) ** 2 == 10_000
    assert [tuple(model) for model in explore(data).failures] == failing[:1]

    events = recorded(symbolic_execution.run, preset(topic, "infeasible-branch"))
    assert sum(1 for event in events if event["op"] == "nodes.note" and event["text"] == "unsat") >= 1
    assert "1 reach fail()" in notes(events)[-1]

    data = preset(topic, "loop")
    outcomes = [outcome for outcome, _ in explore(data).outcomes]
    assert outcomes.count("cut") == 1 and outcomes.count("BUG") == 1
    assert len(outcomes) == data["unroll"] + 2  # one path for each number of iterations, and the cut


# -- taint tracking --------------------------------------------------------------------------


def analyse_taint(data: dict):
    """The static analysis and the real run, as the topic performs them."""
    t = Tracer.none()
    program = taint_tracking.Program(data)
    table = t.table("code", program.labels, program.variables + ["ran"])
    flows = t.table("flows", [], ["steps", "in the run"])
    analysis = taint_tracking.StaticAnalysis(program, table, flows, t)
    analysis.block(program.body)
    real = taint_tracking.Run(program, table)
    real.block(program.body)
    reported = {(program.source_rows[k] + 1, row + 1) for k, row in analysis.found}
    happened = {(program.source_rows[k] + 1, row + 1) for k, row in real.happened}
    return reported, happened


def line_numbers(data: dict) -> dict[int, int]:
    """The line each statement is printed on, by the identity of its dict."""
    lines: dict[int, int] = {}
    count = 0

    def number(statements: list[dict]) -> None:
        nonlocal count
        for statement in statements:
            count += 1
            lines[id(statement)] = count
            if "if" in statement:
                number(statement["then"])
                if statement.get("else"):
                    count += 1  # the line that says `else:`
                    number(statement["else"])

    number(data["body"])
    for function in data.get("functions", []):
        count += 1  # the header
        number(function["body"])
        count += 1  # the return
    return lines


class NeedsChoice(Exception):
    """A forced run met an `if` it has no instruction for."""


def flows_along(data: dict, lines: dict[int, int], choices: list[bool]) -> set[tuple[int, int]]:
    """Run the program with the i-th `if` it meets going the way choices[i] says, whatever its
    condition. A value is the set of source lines whose result went into it. Returns every
    (source line, sink line) that happened."""
    functions = {function["name"]: function for function in data.get("functions", [])}
    flows: set[tuple[int, int]] = set()
    used = 0

    def taint(token: str, env: dict) -> frozenset:
        return env.get(token, frozenset()) if token[0].islower() else frozenset()

    def block(statements: list[dict], env: dict) -> None:
        nonlocal used
        for statement in statements:
            if "if" in statement:
                if used == len(choices):
                    raise NeedsChoice
                used += 1
                block(statement["then"] if choices[used - 1] else statement.get("else", []), env)
                continue
            if "call" not in statement:
                env[statement["def"]] = frozenset().union(*[taint(token, env) for token in statement["expr"][::2]])
                continue
            arriving = [taint(token, env) for token in statement["args"]]
            name = statement["call"]
            result = frozenset().union(*arriving)  # what an unknown function returns
            if name in data["sources"]:
                result = frozenset([lines[id(statement)]])
            elif name in data["sinks"]:
                flows.update((source, lines[id(statement)]) for source in result)
                result = frozenset()
            elif name in data["sanitisers"]:
                result = frozenset()
            elif name in functions:
                inner = dict(zip(functions[name]["params"], arriving))
                block(functions[name]["body"], inner)
                result = inner.get(functions[name]["result"], frozenset())
            if "def" in statement:
                env[statement["def"]] = result

    block(data["body"], {})
    return flows


def flows_on_every_path(data: dict) -> list[set[tuple[int, int]]]:
    lines = line_numbers(data)
    found = []
    pending: list[list[bool]] = [[]]
    while pending:
        choices = pending.pop()
        try:
            found.append(flows_along(data, lines, choices))
        except NeedsChoice:
            pending.extend([choices + [True], choices + [False]])
    return found


@given(seeds)
def test_taint_analysis_reports_exactly_the_flows_of_some_path_and_the_run_is_one_of_them(seed):
    data = program_with_sources_and_sinks(Prng(seed))
    reported, happened = analyse_taint(data)
    paths = flows_on_every_path(data)
    assert reported == set().union(*paths)  # nothing missed, and nothing no path could produce
    assert happened in paths
    assert happened <= reported


@given(seeds)
def test_taint_routes_lead_from_the_source_to_the_sink(seed):
    data = program_with_sources_and_sinks(Prng(seed))
    events = recorded(taint_tracking.run, data)
    reported, happened = analyse_taint(data)
    routes = [event["label"] for event in events if event["op"] == "grid.add_row" and event["id"] == "flows"]
    assert len(routes) == len(reported)
    for label in routes:
        numbers = [int(number) for number in label.split("lines ")[1].split(" > ")]
        assert (numbers[0], numbers[-1]) in reported
        assert len(numbers) >= 2
    assert variables(events)["flows reported"] == len(reported)
    assert variables(events)["flows in the run"] == len(happened)


def test_taint_presets_report_and_confirm_what_their_titles_say():
    topic = "developer-tools/taint-tracking"
    assert analyse_taint(preset(topic, "direct-flow")) == ({(1, 7)}, {(1, 7)})
    reported, happened = analyse_taint(preset(topic, "sanitiser"))
    assert reported == happened == {(1, 6)}
    reported, happened = analyse_taint(preset(topic, "helper-function"))
    assert reported == happened and len(reported) == 1
    reported, happened = analyse_taint(preset(topic, "false-alarm"))
    assert reported == {(1, 7)} and happened == set()
    assert "false alarm" in notes(recorded(taint_tracking.run, preset(topic, "false-alarm")))[-1]


# -- e-graphs --------------------------------------------------------------------------------


def read_term(source: str):
    """`(* a 2)` as ("*", "a", "2"); a bare word as itself."""
    tokens = source.replace("(", " ( ").replace(")", " ) ").split()

    def read(at: int):
        if tokens[at] != "(":
            return tokens[at], at + 1
        parts = [tokens[at + 1]]
        at += 2
        while tokens[at] != ")":
            part, at = read(at)
            parts.append(part)
        return tuple(parts), at + 1

    return read(0)[0]


def plain(term: e_graph.Term):
    return term.op if not term.kids else (term.op, *[plain(kid) for kid in term.kids])


def value_of(term, env: dict) -> Fraction | None:
    """The exact value of a term, or None where it divides by zero."""
    if isinstance(term, str):
        return env[term] if term in env else Fraction(int(term))
    left, right = value_of(term[1], env), value_of(term[2], env)
    if left is None or right is None:
        return None
    if term[0] == "+":
        return left + right
    if term[0] == "*":
        return left * right
    if term[0] == "/":
        return None if right == 0 else left / right
    assert term[0] == "<<" and right.denominator == 1 and right >= 0
    return left * 2 ** int(right)


def price(term, costs: dict) -> int:
    if isinstance(term, str):
        return costs.get(term, 1)
    return costs.get(term[0], 1) + sum(price(kid, costs) for kid in term[1:])


def fits(pattern, term, bound: dict) -> bool:
    if isinstance(pattern, str):
        if not pattern.startswith("?"):
            return pattern == term
        return bound.setdefault(pattern, term) == term
    return (isinstance(term, tuple) and term[0] == pattern[0] and len(term) == len(pattern)
            and all(fits(p, kid, bound) for p, kid in zip(pattern[1:], term[1:])))


def fill(pattern, bound: dict):
    if isinstance(pattern, str):
        return bound.get(pattern, pattern)
    return (pattern[0], *[fill(part, bound) for part in pattern[1:]])


def one_step_away(term, rules: list[tuple]) -> list:
    """Every term that one use of one rule, anywhere in the term, turns it into."""
    out = []
    for lhs, rhs in rules:
        bound: dict = {}
        if fits(lhs, term, bound):
            out.append(fill(rhs, bound))
    if isinstance(term, tuple):
        for k in range(1, len(term)):
            out.extend(term[:k] + (changed,) + term[k + 1:] for changed in one_step_away(term[k], rules))
    return out


def saturate(data: dict):
    """What the topic computes: the greedy result, the e-graph, whether it saturated, the best term."""
    t = Tracer.none()
    expression = e_graph.parse(data["expression"])
    rules = [e_graph.Rule(rule["name"], e_graph.parse(rule["lhs"]), e_graph.parse(rule["rhs"])) for rule in data["rules"]]
    rule_table = t.table("rules", [rule.name for rule in rules], ["matches", "merges"])
    stuck = e_graph.greedy(expression, rules, data["max_greedy_steps"], t)
    graph = e_graph.EGraph(data["costs"], data["max_nodes"], t)
    root = graph.add_term(expression)
    saturated = graph.saturate(rules, rule_table, data["max_iterations"])
    return plain(stuck), graph, saturated, plain(graph.extract(root))


@given(seeds, st.tuples(st.integers(-4, 9), st.integers(-4, 9), st.integers(-4, 9)))
def test_e_graph_answer_has_the_value_of_the_expression_and_costs_no_more(seed, point):
    data = expression_and_rules(Prng(seed))
    original = read_term(data["expression"])
    stuck, _, _, best = saturate(data)
    env = dict(zip("abc", map(Fraction, point)))
    expected = value_of(original, env)
    if expected is not None:  # the rules are sound wherever the expression divides by nothing that is zero
        assert value_of(best, env) == expected
        assert value_of(stuck, env) == expected
    assert price(best, data["costs"]) <= price(original, data["costs"])


@given(seeds)
def test_e_graph_once_saturated_beats_every_term_that_rewriting_can_reach(seed):
    data = expression_and_rules(Prng(seed))
    stuck, graph, saturated, best = saturate(data)
    # Whatever the limits, no term is stored twice: live nodes differ in operator or in argument classes.
    keys = [(graph.op[node], tuple(graph.find(arg) for arg in graph.args[node]))
            for node in range(graph.size()) if graph.alive[node]]
    assert len(keys) == len(set(keys))
    assert graph.size() <= data["max_nodes"]
    if not saturated:
        return
    rules = [(read_term(rule["lhs"]), read_term(rule["rhs"])) for rule in data["rules"]]
    reached = [read_term(data["expression"])]
    k = 0
    while k < len(reached) and len(reached) < 400:
        for term in one_step_away(reached[k], rules):
            if term not in reached:
                reached.append(term)
        k += 1
    assert stuck in reached or data["max_greedy_steps"] == 0
    cheapest = min(price(term, data["costs"]) for term in reached)
    assert price(best, data["costs"]) <= cheapest
    assert price(best, data["costs"]) <= price(stuck, data["costs"])


def test_e_graph_presets_show_greedy_stuck_saturation_and_the_limit():
    topic = "developer-tools/e-graph"
    data = preset(topic, "shift-or-cancel")
    stuck, _, saturated, best = saturate(data)
    assert saturated and best == "a" and stuck == ("/", ("<<", "a", "1"), "2")
    assert price(stuck, data["costs"]) > price(best, data["costs"])
    _, graph, saturated, best = saturate(preset(topic, "saturates-quickly"))
    assert saturated and best == "a" and graph.size() == 6
    data = preset(topic, "keeps-growing")
    _, graph, saturated, _ = saturate(data)
    assert not saturated and graph.size() == data["max_nodes"]


# -- Datalog ---------------------------------------------------------------------------------


def evaluate_datalog(data: dict, method: str):
    t = Tracer.none()
    engine = datalog_evaluation.Engine(t.graph("functions", data["functions"]), dict(data, methods=[method]), t)
    firings = engine.evaluate(method == "semi-naive", 0)
    facts = {(engine.relations[r], *[engine.graph.label(c) for c in fact])
             for r in range(len(engine.relations)) for fact in engine.facts[r]}
    assert sum(len(facts_of) for facts_of in engine.facts) == len(facts)  # a fact is stored once
    return engine, firings, facts


def ground(atom: list[str], env: dict) -> tuple:
    return (atom[0], *[env.get(term, term) for term in atom[1:]])


def satisfying(rule: dict, facts: set, names: list[str]) -> list[dict]:
    """Every assignment of functions to the variables of a rule under which its whole body holds."""
    unknowns = sorted({term for atom in rule["body"] for term in atom[1:] if term[0].isupper()})
    found = []
    for values in itertools.product(names, repeat=len(unknowns)):
        env = dict(zip(unknowns, values))
        if all(ground(atom, env) in facts for atom in rule["body"]):
            found.append(env)
    return found


def least_model(data: dict) -> set:
    """Everything that follows, by trying every assignment for every rule until nothing is added."""
    names = [node["label"] for node in data["functions"]["nodes"]]
    facts = {(data["edge_relation"], names[u], names[v]) for u, v in data["functions"]["edges"]}
    facts |= {tuple(fact) for fact in data["facts"]}
    while True:
        derived = {ground(rule["head"], env) for rule in data["rules"] for env in satisfying(rule, facts, names)}
        if derived <= facts:
            return facts
        facts |= derived


@given(seeds)
def test_datalog_both_methods_derive_exactly_the_least_model(seed):
    data = call_graph_and_rules(Prng(seed))
    expected = least_model(data)
    engine, _, naive = evaluate_datalog(data, "naive")
    assert naive == expected
    _, _, semi = evaluate_datalog(data, "semi-naive")
    assert semi == expected
    # The answer to the query: the facts that fit its pattern.
    query = data["query"]
    answers = set()
    for fact in expected:
        bound: dict = {}
        if fact[0] == query[0] and all(bound.setdefault(term, value) == value if term[0].isupper() else term == value
                                       for term, value in zip(query[1:], fact[1:])):
            answers.add(" ".join(bound.values()))
    given_answers = engine.answer()
    assert len(given_answers) == len(set(given_answers))
    assert set(given_answers) == answers


@given(seeds)
def test_datalog_semi_naive_joins_each_combination_of_facts_once(seed):
    data = call_graph_and_rules(Prng(seed))
    names = [node["label"] for node in data["functions"]["nodes"]]
    model = least_model(data)
    _, naive_firings, _ = evaluate_datalog(data, "naive")
    _, semi_firings, _ = evaluate_datalog(data, "semi-naive")
    assert semi_firings == sum(len(satisfying(rule, model, names)) for rule in data["rules"])
    assert naive_firings >= semi_firings


@given(seeds)
def test_datalog_methods_derive_each_fact_in_the_same_round(seed):
    data = call_graph_and_rules(Prng(seed))

    def rounds(method: str) -> dict:
        events = recorded(datalog_evaluation.run, dict(data, methods=[method]))
        tables = {event["id"] for event in events if event["op"] == "grid.new"} - {"rule firings"}
        return {(event["id"], event["r"], event["c"]): event["value"]
                for event in events if event["op"] == "grid.set" and event["id"] in tables}

    assert rounds("naive") == rounds("semi-naive")


def test_datalog_presets_answer_the_query_and_count_the_firings():
    topic = "developer-tools/datalog-evaluation"
    events = recorded(datalog_evaluation.run, preset(topic, "call-chain"))
    assert notes(events)[-1] == "reaches(X, wipe) holds for clean, parse, load, main"
    data = preset(topic, "call-cycle")
    assert any(fact[0] == "reaches" and fact[1] == fact[2] for fact in least_model(data))  # a function reaches itself
    assert notes(recorded(datalog_evaluation.run, data))[-1] == "reaches(X, wipe) holds for handle, poll, main"
    data = preset(topic, "naive-against-semi-naive")
    assert evaluate_datalog(data, "naive")[1] == 66 and evaluate_datalog(data, "semi-naive")[1] == 17
    data = preset(topic, "two-relations")
    risky = {fact[1] for fact in least_model(data) if fact[0] == "risky"}
    assert notes(recorded(datalog_evaluation.run, data))[-1] == "risky(X) holds for load, tidy, main"
    assert risky == {"load", "tidy", "main"}


# -- LR parsing ------------------------------------------------------------------------------


def build_table(rules: list[list[str]]):
    table = lr_parsing.Table([(head, body) for head, body in rules], Tracer.none())
    return table, table.fill()


def parse_lr(data: dict):
    """The parser after it has run, or None if the grammar has conflicts."""
    t = Tracer.none()
    table = lr_parsing.Table([(head, body) for head, body in data["rules"]], t)
    if table.fill() > 0:
        return None
    parser = lr_parsing.Parser(table, t.text("input", data["input"] + "$"), t)
    accepted = parser.parse()
    assert accepted == (parser.error_at == -1)
    return parser


def spans(rules: list[list[str]], text: str) -> set[tuple[str, int, int]]:
    """(X, i, j) for every symbol X that derives text[i:j], by applying the rules until nothing is added."""
    n = len(text)
    derives = {(text[i], i, i + 1) for i in range(n)}
    changed = True
    while changed:
        changed = False
        for head, body in rules:
            for i in range(n):
                ends = {i}
                for symbol in body:
                    ends = {j for e in ends for j in range(e + 1, n + 1) if (symbol, e, j) in derives}
                for j in ends:
                    if (head, i, j) not in derives:
                        derives.add((head, i, j))
                        changed = True
    return derives


def starts_a_sentence(rules: list[list[str]], text: str) -> bool:
    """Whether some sentence of the grammar begins with the text. Every symbol of the grammars
    used here derives something, so a symbol can always be completed once the text has run out."""
    n = len(text)
    derives = spans(rules, text)
    symbols = {symbol for head, body in rules for symbol in head + body}
    # (X, i): X derives a string that begins with text[i:].
    opens = {(symbol, n) for symbol in symbols}
    if n > 0:
        opens.add((text[n - 1], n - 1))
    changed = True
    while changed:
        changed = False
        for head, body in rules:
            for i in range(n + 1):
                at = {i}
                for symbol in body:
                    if any((symbol, e) in opens for e in at) and (head, i) not in opens:
                        opens.add((head, i))
                        changed = True
                    at = {j for e in at for j in range(e + 1, n + 1) if (symbol, e, j) in derives}
    return (rules[0][0], 0) in opens


def count_trees(rules: list[list[str]], text: str) -> int:
    """The number of parse trees of the text. The grammars used here have no rule cycles A => A."""
    @functools.lru_cache(maxsize=None)
    def count(symbol: str, i: int, j: int) -> int:
        if not symbol.isupper():
            return int(j == i + 1 and text[i] == symbol)
        return sum(ways(body, i, j) for head, body in rules if head == symbol)

    def ways(body: str, i: int, j: int) -> int:
        if len(body) == 1:
            return count(body, i, j)
        return sum(count(body[0], i, m) * ways(body[1:], m, j) for m in range(i + 1, j - len(body) + 2))

    return count(rules[0][0], 0, len(text)) if text else 0


def leaves(tree: lr_parsing.Tree) -> str:
    return tree.symbol if not tree.kids else "".join(leaves(kid) for kid in tree.kids)


def follows_the_rules(tree: lr_parsing.Tree, rules: list[list[str]]) -> bool:
    if not tree.kids:
        return not tree.symbol.isupper()
    body = "".join(kid.symbol for kid in tree.kids)
    return [tree.symbol, body] in rules and all(follows_the_rules(kid, rules) for kid in tree.kids)


@given(seeds)
def test_lr_parser_accepts_exactly_the_sentences_and_stops_at_the_first_bad_token(seed):
    data = grammar_and_input(Prng(seed))
    rules, text = data["rules"], data["input"]
    parser = parse_lr(data)
    ambiguous = count_trees(rules, text) > 1
    if parser is None:
        return
    assert not ambiguous  # a grammar with two trees for one sentence always has a conflict
    is_sentence = (rules[0][0], 0, len(text)) in spans(rules, text)
    assert (parser.error_at == -1) == is_sentence
    if is_sentence:
        assert parser.root.symbol == rules[0][0]
        assert leaves(parser.root) == text
        assert follows_the_rules(parser.root, rules)
        return
    # Everything before the error can still begin a sentence; with the token at the error it cannot.
    stopped = parser.error_at
    assert starts_a_sentence(rules, text[:stopped])
    assert stopped == len(text) or not starts_a_sentence(rules, text[:stopped + 1])


@given(seeds)
def test_lr_tables_have_conflicts_for_the_grammars_that_are_not_slr(seed):
    prng = Prng(seed)
    for number, rules in enumerate(GRAMMARS):
        _, conflicts = build_table(rules)
        # 5 and 6 are ambiguous; 7 is the textbook grammar that is unambiguous yet not SLR(1).
        assert (conflicts > 0) == (number in (5, 6, 7))
        text = sentence(prng, rules, rules[0][0], 3)[:12]
        trees = count_trees(rules, text)
        assert trees >= 1 or len(text) == 12
        if trees > 1:
            assert conflicts > 0
        if number == 7:
            assert trees <= 1


def test_lr_follow_sets_match_what_the_sentential_forms_show():
    for rules in GRAMMARS:
        table, _ = build_table(rules)
        # Every string of symbols the start symbol can be rewritten to, up to eight symbols long.
        forms = {rules[0][0]}
        pending = [rules[0][0]]
        while pending:
            form = pending.pop()
            for at, symbol in enumerate(form):
                for head, body in rules:
                    changed = form[:at] + body + form[at + 1:]
                    if head == symbol and len(changed) <= 8 and changed not in forms:
                        forms.add(changed)
                        pending.append(changed)
        seen = {(form[at], (form + "$")[at + 1]) for form in forms for at in range(len(form))}
        for a, nonterminal in enumerate(table.nonterminals):
            for x, terminal in enumerate(table.terminals):
                assert table.follow[a][x] == ((nonterminal, terminal) in seen)


def test_lr_error_message_lists_every_token_that_could_have_come_next():
    for rules in GRAMMARS:
        table, conflicts = build_table(rules)
        if conflicts > 0:
            continue
        terminals = table.terminals[:-1]
        for length in range(4):
            for letters in itertools.product(terminals, repeat=length):
                text = "".join(letters)
                if not starts_a_sentence(rules, text):
                    continue
                data = {"rules": rules, "input": text + "?"}  # a token that no grammar here has
                assert parse_lr(data).error_at == length
                expected = set(notes(recorded(lr_parsing.run, data))[-1].split("expected ")[1].split(" or "))
                # SLR(1) may list a token too many, but never leaves out one that fits.
                assert {token for token in terminals if starts_a_sentence(rules, text + token)} <= expected
                assert ("$" in expected) or (rules[0][0], 0, length) not in spans(rules, text)


def test_lr_presets_parse_report_and_conflict_as_their_titles_say():
    topic = "strings/lr-parsing"
    parser = parse_lr(preset(topic, "precedence"))
    root = parser.root
    assert [kid.symbol for kid in root.kids] == ["E", "+", "T"]
    assert leaves(root.kids[0]) == "x" and leaves(root.kids[2]) == "x*x"  # the product is one operand of the sum
    parser = parse_lr(preset(topic, "brackets"))
    assert leaves(parser.root) == "(x+x)*x" and [kid.symbol for kid in parser.root.kids] == ["T"]
    data = preset(topic, "syntax-error")
    assert parse_lr(data).error_at == data["input"].index("+*") + 1
    assert notes(recorded(lr_parsing.run, data))[-1] == "Syntax error at position 3: found '*', expected x"
    data = preset(topic, "conflict")
    assert parse_lr(data) is None
    assert count_trees(data["rules"], "x+x*x") == 2
    assert variables(recorded(lr_parsing.run, data))["accepted"] == "no parser"
