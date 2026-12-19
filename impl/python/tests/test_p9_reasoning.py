"""Clause-learning SAT, Prolog-style resolution, program synthesis, program repair, RRT, imitation
learning, actor-critic and belief propagation, each checked against an independent reference."""

import io
import itertools
import json
import math
import operator
import statistics
from fractions import Fraction
from pathlib import Path

from hypothesis import assume, given, settings
from hypothesis import strategies as st

from algoviz import Prng, Tracer
from fuzzing.p9_reasoning import (actor_critic_world, broken_program, examples_to_fit, formula, graphical_model,
                                  logic_program, obstacle_course, sloping_world)
from topics.developer_tools import automated_program_repair as apr
from topics.developer_tools import program_synthesis
from topics.game_search import (actor_critic, cdcl_sat_solver, imitation_learning, policy_gradient,
                                rrt_motion_planning, sld_resolution)
from topics.machine_learning import belief_propagation

seeds = st.integers(min_value=0, max_value=2**63)
CATALOG = Path(__file__).resolve().parents[3] / "catalog"


def lesson_input(topic: str, name: str) -> dict:
    return json.loads((CATALOG / topic / "inputs" / f"{name}.json").read_text(encoding="utf-8"))


def recorded(run, data: dict) -> list[dict]:
    """The events a topic records for an input."""
    out = io.StringIO()
    run(data, Tracer(out))
    return [json.loads(line) for line in out.getvalue().splitlines()]


# -- clause-learning SAT solver ---------------------------------------------------------------


def models(variables: int, clauses: list[list[int]]) -> list[tuple[bool, ...]]:
    """Every assignment that satisfies the formula, by trying all of them."""
    found = []
    for values in itertools.product([False, True], repeat=variables):
        if all(any(values[abs(lit) - 1] == (lit > 0) for lit in clause) for clause in clauses):
            found.append(values)
    return found


@given(seeds)
def test_cdcl_agrees_with_trying_every_assignment(seed):
    data = formula(Prng(seed))
    truth = models(data["variables"], data["clauses"])
    for learning in (True, False):
        assignment, _ = cdcl_sat_solver.satisfiable(data["variables"], data["clauses"], learning, Tracer.none())
        assert (assignment is not None) == (len(truth) > 0)
        if assignment is not None:
            # Variables left at 0 may take either value: the clauses must hold on the others alone.
            for clause in data["clauses"]:
                assert any(assignment[abs(lit) - 1] == (1 if lit > 0 else -1) for lit in clause)


@given(seeds)
def test_every_learned_clause_follows_from_the_formula(seed):
    data = formula(Prng(seed))
    _, solver = cdcl_sat_solver.satisfiable(data["variables"], data["clauses"], True, Tracer.none())
    learned = solver.clauses[len(data["clauses"]):]
    assert len(learned) == solver.learned
    for model in models(data["variables"], data["clauses"]):
        for clause in learned:
            assert any(model[abs(lit) - 1] == (lit > 0) for lit in clause)


@given(st.lists(st.integers(1, 6), min_size=1, max_size=4, unique=True), st.lists(st.integers(1, 6), min_size=1, max_size=4, unique=True),
       st.data())
def test_a_resolvent_holds_wherever_both_of_its_parents_do(first, second, data):
    pivot = data.draw(st.sampled_from(first))
    signs = data.draw(st.lists(st.booleans(), min_size=12, max_size=12))
    a = [v if signs[v - 1] else -v for v in first if v != pivot] + [pivot]
    b = [v if signs[v + 5] else -v for v in second if v != pivot] + [-pivot]
    resolvent = cdcl_sat_solver.resolve(a, b, pivot)
    assert pivot not in [abs(lit) for lit in resolvent]
    for values in itertools.product([False, True], repeat=6):
        holds = lambda clause: any(values[abs(lit) - 1] == (lit > 0) for lit in clause)
        if holds(a) and holds(b):
            assert holds(resolvent) or not resolvent


def test_learning_meets_fewer_conflicts_on_the_lesson_formula():
    data = lesson_input("game-search/cdcl-sat-solver", "learned-clause")
    _, with_learning = cdcl_sat_solver.satisfiable(data["variables"], data["clauses"], True, Tracer.none())
    _, without = cdcl_sat_solver.satisfiable(data["variables"], data["clauses"], False, Tracer.none())
    assert (with_learning.conflicts, without.conflicts) == (2, 5)
    assert with_learning.clauses[-2:] == [[-1, -4], [-1]]
    plain = lesson_input("game-search/cdcl-sat-solver", "no-learning")
    assert plain["clauses"] == data["clauses"] and not plain["learning"]


def test_the_pigeonhole_formula_ends_in_the_empty_clause():
    data = lesson_input("game-search/cdcl-sat-solver", "unsatisfiable")
    assert models(data["variables"], data["clauses"]) == []
    events = recorded(cdcl_sat_solver.run, data)
    assert [e["value"] for e in events if e["op"] == "var" and e["name"] == "resolvent"][-1] == "the empty clause"


# -- Prolog-style resolution --------------------------------------------------------------------


def least_model(program: list[list[list[str]]], constants: list[str]) -> set[tuple[str, ...]]:
    """Every fact that follows from a program, bottom up: apply every rule to every choice of constants
    for its variables until nothing new appears."""
    facts: set[tuple[str, ...]] = set()
    while True:
        new = set()
        for clause in program:
            names = sorted({term for atom in clause for term in atom[1:] if sld_resolution.is_variable(term)})
            for values in itertools.product(constants, repeat=len(names)):
                bound = dict(zip(names, values))
                ground = [tuple([atom[0]] + [bound.get(term, term) for term in atom[1:]]) for atom in clause]
                if all(atom in facts for atom in ground[1:]) and ground[0] not in facts:
                    new.add(ground[0])
        if not new:
            return facts
        facts |= new


def solutions(data: dict) -> set[tuple[str, ...]]:
    """The values of the query's variables for which every atom of the query is in the least model."""
    constants = sorted({term for clause in data["program"] for atom in clause for term in atom[1:]
                        if not sld_resolution.is_variable(term)}
                       | {term for atom in data["query"] for term in atom[1:] if not sld_resolution.is_variable(term)})
    facts = least_model(data["program"], constants)
    names = []
    for atom in data["query"]:
        for term in atom[1:]:
            if sld_resolution.is_variable(term) and term not in names:
                names.append(term)
    found = set()
    for values in itertools.product(constants, repeat=len(names)):
        bound = dict(zip(names, values))
        if all(tuple([atom[0]] + [bound.get(term, term) for term in atom[1:]]) in facts for atom in data["query"]):
            found.add(values)
    return found


@given(seeds)
def test_resolution_finds_exactly_what_follows_from_the_program(seed):
    data = logic_program(Prng(seed))
    search = sld_resolution.answer(data, Tracer.none())
    truth = solutions(data)
    answers = {tuple(values) for values in search.answers}
    assert answers <= truth  # sound even when the search was cut short
    if search.stopped == "":
        assert answers == truth  # and complete when the whole tree was searched


@given(seeds)
def test_resolution_leaves_no_binding_behind(seed):
    data = logic_program(Prng(seed))
    search = sld_resolution.answer(data, Tracer.none())
    if search.stopped == "":
        assert search.binding == {} and search.bound == []
    events = recorded(sld_resolution.run, data)
    depth = {"goals": 0, "bindings": 0}
    for e in events:
        if e["op"] == "seq.push_back":
            depth[e["id"]] += 1
        elif e["op"] == "seq.pop_back":
            depth[e["id"]] -= 1
            assert depth[e["id"]] >= 0
    if search.stopped == "":
        # Every binding has been undone, and the query is back on the list of goals, as it started.
        assert depth == {"goals": len(data["query"]), "bindings": 0}


def test_rule_order_decides_whether_the_ancestor_query_ends():
    good = sld_resolution.answer(lesson_input("game-search/sld-resolution", "ancestor"), Tracer.none())
    assert good.stopped == "" and good.answers == [["bob"], ["pat"], ["jim"]]
    looping = lesson_input("game-search/sld-resolution", "left-recursion")
    bad = sld_resolution.answer(looping, Tracer.none())
    assert bad.stopped != "" and bad.answers == []
    assert solutions(looping) == {("bob",), ("pat",), ("jim",)}  # the answers are there; the search never gets to them
    family = sld_resolution.answer(lesson_input("game-search/sld-resolution", "grandchildren"), Tracer.none())
    assert family.answers == [["ann"], ["pat"], ["joe"]]
    assert sld_resolution.answer(lesson_input("game-search/sld-resolution", "no-answer"), Tracer.none()).answers == []


# -- program synthesis by example -----------------------------------------------------------------

OPERATIONS = {"+": operator.add, "-": operator.sub, "*": operator.mul, "max": max}


def all_behaviours(data: dict, size: int, cache: dict) -> set[tuple[int, ...]]:
    """The output vectors of every expression of exactly this size, with no pruning at all."""
    if size not in cache:
        rows = [example["args"] for example in data["examples"]]
        if size == 1:
            found = {tuple(args[k] for args in rows) for k in range(len(data["inputs"]))}
            found |= {tuple(c for _ in rows) for c in data["constants"]}
        else:
            found = set()
            for left in range(1, size - 1, 2):
                for a in all_behaviours(data, left, cache):
                    for b in all_behaviours(data, size - 1 - left, cache):
                        for op in data["operators"]:
                            found.add(tuple(OPERATIONS[op](x, y) for x, y in zip(a, b)))
        cache[size] = found
    return cache[size]


@given(seeds)
@settings(deadline=None)
def test_synthesis_finds_a_smallest_program_that_fits(seed):
    data = examples_to_fit(Prng(seed))
    data["max_size"] = min(data["max_size"], 5)
    data["max_candidates"] = 100_000  # no limit in practice: the size limit ends the search
    wanted = tuple(example["want"] for example in data["examples"])
    smallest = next((size for size in range(1, data["max_size"] + 1, 2) if wanted in all_behaviours(data, size, {})), None)
    for prune in (True, False):
        data["prune"] = prune
        search, found = program_synthesis.synthesise(data, Tracer.none())
        if smallest is None:
            assert found == -1
            continue
        program = search.bank[found]
        assert program.size == smallest
        # The text is ordinary arithmetic: evaluate it without the synthesiser's help.
        for example in data["examples"] + data["held_out"]:
            scope = dict(zip(data["inputs"], example["args"]), max=max)
            assert eval(program.text, {"__builtins__": {}}, scope) == search.value(found, example["args"])
        for example in data["examples"]:
            assert search.value(found, example["args"]) == example["want"]


@given(seeds)
@settings(deadline=None)
def test_pruning_keeps_one_expression_per_behaviour_and_loses_none(seed):
    data = examples_to_fit(Prng(seed))
    data.update(prune=True, max_size=min(data["max_size"], 5), max_candidates=100_000)
    data["examples"] = [dict(example, want=10**6) for example in data["examples"]]  # nothing fits: search it all
    search, found = program_synthesis.synthesise(data, Tracer.none())
    assert found == -1
    kept = [tuple(e.values) for e in search.bank]
    assert len(kept) == len(set(kept))
    cache: dict = {}
    everything = set().union(*(all_behaviours(data, size, cache) for size in range(1, data["max_size"] + 1, 2)))
    assert set(kept) == everything


@given(seeds)
def test_the_limit_on_candidates_is_never_exceeded(seed):
    data = examples_to_fit(Prng(seed))
    search, _ = program_synthesis.synthesise(data, Tracer.none())
    assert search.tried <= max(data["max_candidates"], len(data["inputs"]) + len(data["constants"]))


def test_the_lesson_counts_for_synthesis():
    data = lesson_input("developer-tools/program-synthesis", "found")
    search, found = program_synthesis.synthesise(data, Tracer.none())
    assert (search.bank[found].text, search.tried, len(search.bank)) == ("(x * (x + x)) - 1", 370, 77)
    capped, missing = program_synthesis.synthesise(lesson_input("developer-tools/program-synthesis", "no-pruning"), Tracer.none())
    assert missing == -1 and capped.capped and capped.tried == 1000
    data.update(prune=False, max_candidates=100_000)
    unpruned, found = program_synthesis.synthesise(data, Tracer.none())
    assert (unpruned.bank[found].text, unpruned.tried) == ("(x * (x + x)) - 1", 1471)
    few = lesson_input("developer-tools/program-synthesis", "too-few-examples")
    search, found = program_synthesis.synthesise(few, Tracer.none())
    assert search.bank[found].text == "x + (x - 1)"
    assert [search.value(found, example["args"]) for example in few["held_out"]] == [3, 5, 7]
    outside = lesson_input("developer-tools/program-synthesis", "outside-the-language")
    search, found = program_synthesis.synthesise(outside, Tracer.none())
    assert found == -1 and not search.capped and search.tried == 461


# -- automated program repair ----------------------------------------------------------------------

COMPARISONS = {"<": operator.lt, "<=": operator.le, ">": operator.gt, ">=": operator.ge, "==": operator.eq, "!=": operator.ne}


def interpret(program: list[list[str]], names: list[str], args: list[int]) -> tuple[int, set[int]]:
    """A second interpreter for the toy language, written the short way."""
    env = dict(zip(names, args))
    read = lambda text: int(text) if text.lstrip("-").isdigit() else env.get(text, 0)
    last, ran = 0, set()
    for at, (when, result, left, op, right) in enumerate(program):
        if when and bool(read(when.lstrip("!"))) == when.startswith("!"):
            continue
        ran.add(at)
        last = int(COMPARISONS[op](read(left), read(right))) if op in COMPARISONS else OPERATIONS[op](read(left), read(right))
        env[result] = last
    return last, ran


def passing(program: list[list[str]], names: list[str], tests: list[dict]) -> bool:
    return all(interpret(program, names, test["args"])[0] == test["expect"] for test in tests)


def run_repair(data: dict) -> tuple[list[int], tuple[int, int, str] | None, list[list[str]]]:
    t = Tracer.none()
    program = [list(line) for line in data["program"]]
    lines = [str(at) for at in range(len(program))]
    code = t.table("program", lines, ["when", "result", "left", "op", "right"])
    spectrum = t.table("spectrum", ["verdict"] + lines, [str(k) for k in range(len(data["tests"]) + 1)])
    scores = apr.localise(program, data["inputs"], data["tests"], spectrum)
    tried = t.table("patches", [], [str(k) for k in range(len(data["tests"]) + 1)])
    return scores, apr.repair(program, data["inputs"], data["tests"], scores, code, spectrum, tried, t), program


@given(seeds)
def test_the_two_interpreters_agree(seed):
    data = broken_program(Prng(seed))
    for test in data["tests"] + data["held_out"]:
        result, ran = apr.execute(data["program"], data["inputs"], test["args"])
        assert (result, {at for at, did in enumerate(ran) if did}) == interpret(data["program"], data["inputs"], test["args"])


@given(seeds)
def test_repair_finds_a_patch_exactly_when_some_single_change_passes_every_test(seed):
    data = broken_program(Prng(seed))
    assume(not passing(data["program"], data["inputs"], data["tests"]))
    fixes = []  # every single change, anywhere in the program, that passes the suite
    for at, line in enumerate(data["program"]):
        for column, text in apr.patches_at(line):
            changed = [list(other) for other in data["program"]]
            changed[at][column] = text
            if passing(changed, data["inputs"], data["tests"]):
                fixes.append((at, column, text))
    scores, patch, program = run_repair(data)
    if not fixes:
        assert patch is None and program == data["program"]
    else:
        # A line no failing test runs cannot hold a fix, so searching only suspicious lines loses nothing.
        assert patch in fixes
        assert passing(program, data["inputs"], data["tests"])
        assert all(scores[at] > 0 for at, _, _ in fixes)
        assert scores[patch[0]] == max(scores[at] for at, _, _ in fixes)


@given(seeds)
def test_suspiciousness_is_the_tarantula_ratio(seed):
    data = broken_program(Prng(seed))
    scores, _, _ = run_repair(data)
    verdicts = [interpret(data["program"], data["inputs"], test["args"]) for test in data["tests"]]
    failed = [ran for (result, ran), test in zip(verdicts, data["tests"]) if result != test["expect"]]
    passed = [ran for (result, ran), test in zip(verdicts, data["tests"]) if result == test["expect"]]
    for at in range(len(data["program"])):
        f = sum(1 for ran in failed if at in ran)
        p = sum(1 for ran in passed if at in ran)
        if f == 0:
            assert scores[at] == 0
        else:
            share = Fraction(f, len(failed))
            other = Fraction(p, len(passed)) if passed else Fraction(0)
            assert scores[at] == math.floor(100 * share / (share + other))
    order = apr.by_suspicion(scores)
    assert order == sorted((at for at in range(len(scores)) if scores[at] > 0), key=lambda at: (-scores[at], at))


def test_the_lesson_repairs():
    def outcome(name: str):
        data = lesson_input("developer-tools/automated-program-repair", name)
        scores, patch, program = run_repair(data)
        held = [interpret(program, data["inputs"], test["args"])[0] == test["expect"] for test in data["held_out"]]
        return scores, patch, held

    assert outcome("off-by-one") == ([50, 50, 100], (2, apr.RIGHT, "5"), [True])
    assert outcome("wrong-operator") == ([50, 50, 0], (1, apr.OP, "-"), [True])
    assert outcome("overfitting") == ([50, 50, 0], (0, apr.RIGHT, "59"), [False])
    assert outcome("no-fix") == ([50, 50, 0], None, [])


# -- RRT motion planning ---------------------------------------------------------------------------


def cross(o, a, b) -> Fraction:
    return (a[0] - o[0]) * (b[1] - o[1]) - (a[1] - o[1]) * (b[0] - o[0])


def segments_meet(p, q, r, s) -> bool:
    """Whether two segments share a point, by orientation tests in exact arithmetic."""
    def on(a, b, c):  # c on segment ab, given that the three are in line
        return min(a[0], b[0]) <= c[0] <= max(a[0], b[0]) and min(a[1], b[1]) <= c[1] <= max(a[1], b[1])

    d1, d2, d3, d4 = cross(r, s, p), cross(r, s, q), cross(p, q, r), cross(p, q, s)
    if ((d1 > 0 and d2 < 0) or (d1 < 0 and d2 > 0)) and ((d3 > 0 and d4 < 0) or (d3 < 0 and d4 > 0)):
        return True
    return (d1 == 0 and on(r, s, p)) or (d2 == 0 and on(r, s, q)) or (d3 == 0 and on(p, q, r)) or (d4 == 0 and on(p, q, s))


def touches(a, b, box) -> bool:
    """Whether segment ab touches a rectangle: an end inside it, or a crossing of one of its sides."""
    x0, y0, x1, y1 = box
    if any(x0 <= p[0] <= x1 and y0 <= p[1] <= y1 for p in (a, b)):
        return True
    corners = [(x0, y0), (x1, y0), (x1, y1), (x0, y1)]
    return any(segments_meet(a, b, corners[k], corners[(k + 1) % 4]) for k in range(4))


coordinate = st.integers(-6, 6)


@given(coordinate, coordinate, coordinate, coordinate, coordinate, coordinate, st.integers(0, 5), st.integers(0, 5))
def test_segment_against_rectangle_matches_exact_geometry(ax, ay, bx, by, x0, y0, width, height):
    box = [x0, y0, x0 + width, y0 + height]
    expected = touches((Fraction(ax), Fraction(ay)), (Fraction(bx), Fraction(by)), [Fraction(v) for v in box])
    assert rrt_motion_planning.crosses(float(ax), float(ay), float(bx), float(by), [float(v) for v in box]) == expected


@given(st.floats(min_value=1e-12, max_value=1e12))
def test_square_root_matches_the_library(x):
    assert math.isclose(rrt_motion_planning.square_root(x), math.sqrt(x), rel_tol=1e-12)


@given(seeds)
def test_rrt_grows_a_tree_through_free_space(seed):
    data = obstacle_course(Prng(seed))
    tree, route = rrt_motion_planning.plan(data, Tracer.none())
    exact = lambda v: Fraction(v)
    margin = Fraction(1, 10**6)
    shrunk = [[exact(b[0]) + margin, exact(b[1]) + margin, exact(b[2]) - margin, exact(b[3]) - margin] for b in data["obstacles"]]
    shrunk = [b for b in shrunk if b[0] <= b[2] and b[1] <= b[3]]
    assert tree.parent[0] == -1 and (tree.x[0], tree.y[0]) == tuple(data["start"])
    for node in range(1, len(tree.x)):
        parent = tree.parent[node]
        assert 0 <= parent < node  # a tree: every node hangs from an earlier one
        assert math.dist((tree.x[node], tree.y[node]), (tree.x[parent], tree.y[parent])) <= data["step"] * (1 + 1e-9)
        a, b = (exact(tree.x[parent]), exact(tree.y[parent])), (exact(tree.x[node]), exact(tree.y[node]))
        assert not any(touches(a, b, box) for box in shrunk)
        assert 0 <= tree.x[node] <= 10 and 0 <= tree.y[node] <= 10
    assert len(tree.x) + tree.blocked <= tree.samples + 1 <= data["max_samples"] + 1
    if route:
        assert route[0] == 0
        assert all(tree.parent[route[k]] == route[k - 1] for k in range(1, len(route)))
        assert math.dist((tree.x[route[-1]], tree.y[route[-1]]), data["goal"]) <= data["goal_radius"] * (1 + 1e-9)
        assert route[-1] == len(tree.x) - 1  # the search stops at the first node within reach
    else:
        near = [math.dist((x, y), data["goal"]) <= data["goal_radius"] * (1 - 1e-9) for x, y in zip(tree.x[1:], tree.y[1:])]
        assert not any(near)


def test_the_lesson_medians_for_rrt():
    def samples(name: str, seed: int) -> int:
        data = lesson_input("game-search/rrt-motion-planning", name)
        data["seed"] = seed
        return rrt_motion_planning.plan(data, Tracer.none())[0].samples

    medians = {name: statistics.median(samples(name, seed) for seed in range(1, 31))
               for name in ("open-space", "wall-with-gap", "no-goal-bias", "narrow-passage")}
    assert medians == {"open-space": 38, "wall-with-gap": 79.5, "no-goal-bias": 103.5, "narrow-passage": 174.5}
    shown = {name: samples(name, 12) for name in medians}
    assert shown == {"open-space": 41, "wall-with-gap": 91, "no-goal-bias": 121, "narrow-passage": 268}


# -- imitation learning and DAgger -------------------------------------------------------------------


def build_learner(data: dict):
    t = Tracer.none()
    grid, view = t.grid("expert", data["world"]), t.grid("learner", data["world"])
    world = imitation_learning.World(grid, grid.cell(*data["start"]), grid.cell(*data["goal"]), data["slip"], Prng(data["seed"]))
    return t, world, imitation_learning.Learner(world, view, t)


def train_learner(data: dict):
    t, world, learner = build_learner(data)
    rates = imitation_learning.train(world, learner, data["method"], data["demos"], data["rounds"], data["rollouts"],
                                     data["trials"], data["max_steps"], t.plot("chart", ["success"]), t)
    return world, learner, rates


def all_pairs(world) -> list[list[float]]:
    """Shortest distances between all cells by Floyd-Warshall, as a reference for the expert's search."""
    n = world.grid.size()
    d = [[0 if a == b else math.inf for b in range(n)] for a in range(n)]
    for a in range(n):
        if not world.grid.is_wall(world.grid.row(a), world.grid.col(a)):
            for move in range(4):
                if world.after(a, move) != a:
                    d[a][world.after(a, move)] = 1
    for k in range(n):
        for a in range(n):
            for b in range(n):
                if d[a][k] + d[k][b] < d[a][b]:
                    d[a][b] = d[a][k] + d[k][b]
    return d


@given(seeds)
def test_the_expert_always_steps_towards_the_goal(seed):
    data = sloping_world(Prng(seed))
    _, world, _ = build_learner(data)
    d = all_pairs(world)
    for cell in range(world.grid.size()):
        if world.grid.is_wall(world.grid.row(cell), world.grid.col(cell)) or cell == world.goal or d[cell][world.goal] == math.inf:
            continue
        closer = [move for move in range(4) if d[world.after(cell, move)][world.goal] == d[cell][world.goal] - 1]
        assert world.expert_move(cell) == closer[0]


@given(seeds)
def test_labels_are_the_experts_answers_and_cloning_only_labels_the_experts_path(seed):
    data = sloping_world(Prng(seed))
    world, learner, rates = train_learner(data)
    assert all(0 <= rate <= 100 for rate in rates) and len(rates) == data["rounds"] + 1
    labelled = {cell for cell in range(world.grid.size()) if learner.label[cell] != -1}
    assert all(learner.label[cell] == world.expert_move(cell) for cell in labelled)
    path, cell = set(), world.start
    while cell != world.goal and len(path) < data["max_steps"] and cell not in path:
        path.add(cell)
        cell = world.after(cell, world.expert_move(cell))
    if data["method"] == "cloning" or data["slip"] == 0.0:
        assert labelled <= path  # without slips the learner never leaves the path either
    else:
        assert labelled <= {c for c in range(world.grid.size()) if not world.grid.is_wall(world.grid.row(c), world.grid.col(c))}
    counts = [sum(1 for c in labelled if learner.label[c] == move) for move in range(4)]
    assert counts[learner.default] == max(counts)


@given(seeds)
def test_without_slips_cloning_alone_follows_the_expert(seed):
    data = sloping_world(Prng(seed))
    data["slip"] = 0.0
    world, learner, rates = train_learner(data)
    d = all_pairs(world)
    reachable = d[world.start][world.goal] <= data["max_steps"]
    assert rates == [100 if reachable else 0] * (data["rounds"] + 1)


def test_the_lesson_curves_for_imitation():
    def curve(name: str, seed: int) -> list[int]:
        data = lesson_input("game-search/imitation-learning", name)
        data["seed"] = seed
        return train_learner(data)[2]

    assert curve("cloning", 17) == [43, 42, 57, 60, 50, 39, 48, 46, 46]
    assert curve("dagger", 17) == [43, 54, 69, 72, 69, 84, 100, 100, 100]
    assert curve("no-slips", 17) == [100, 100, 100, 100]
    finals = [curve("dagger", seed)[-1] for seed in range(1, 31)]
    cloned = [curve("cloning", seed)[-1] for seed in range(1, 31)]
    # The numbers the lesson quotes: over thirty seeds DAgger ends at 100% on 21 and never below 78%,
    # while cloning ends between 43% and 61%.
    assert sum(1 for rate in finals if rate == 100) == 21
    assert (min(cloned), max(cloned), min(finals)) == (43, 61, 78)


# -- actor-critic ------------------------------------------------------------------------------------


def make_agent(data: dict, seed: int | None = None):
    t = Tracer.none()
    world = t.grid("world", data["world"])
    agent = actor_critic.Agent(world, world.cell(*data["start"]), world.cell(*data["goal"]), data["step_reward"],
                               data["discount"], data["actor_rate"], data["critic_rate"],
                               Prng(data["seed"] if seed is None else seed))
    return t, world, agent


@given(st.lists(st.floats(-30, 30), min_size=4, max_size=4), st.floats(0, 0.999999))
def test_softmax_and_sampling_match_the_library(preferences, u):
    probabilities = actor_critic.softmax(preferences)
    weights = [math.exp(p - max(preferences)) for p in preferences]
    for mine, theirs in zip(probabilities, weights):
        assert math.isclose(mine, theirs / sum(weights), rel_tol=1e-9, abs_tol=1e-12)
    move = actor_critic.sample(probabilities, u)
    assert sum(probabilities[:move]) <= u + 1e-12 and (move == 3 or u < sum(probabilities[:move + 1]) + 1e-12)


@given(seeds)
@settings(deadline=None)
def test_reinforce_here_is_the_policy_gradient_topic_without_a_baseline(seed):
    data = actor_critic_world(Prng(seed))
    t, world, agent = make_agent(data)
    chart = t.plot("chart", ["reinforce"])
    actor_critic.train(agent, "reinforce", data["episodes"], data["max_steps"], data["chart_every"], chart, None, t)
    other = Tracer.none()
    grid = other.grid("world", data["world"])
    reference = policy_gradient.Reinforce(grid, agent.start, agent.goal, data["step_reward"], 0.0, data["discount"],
                                          data["actor_rate"], False, Prng(data["seed"]), other)
    for _ in range(data["episodes"]):
        reference.learn_from(*reference.run_episode(data["max_steps"]))
    for cell in range(world.size()):
        for move in range(4):
            assert math.isclose(agent.preference[cell][move], reference.preference[cell][move], rel_tol=1e-9, abs_tol=1e-9)


@given(seeds)
def test_one_actor_critic_episode_matches_the_update_written_out(seed):
    data = actor_critic_world(Prng(seed))
    _, world, agent = make_agent(data)
    # The same episode replayed with dictionaries and the library's exp.
    prng = Prng(data["seed"])
    value = {cell: 0.0 for cell in range(world.size())}
    theta = {cell: [0.0] * 4 for cell in range(world.size())}
    cell, steps = agent.start, 0
    while cell != agent.goal and steps < data["max_steps"]:
        weights = [math.exp(p - max(theta[cell])) for p in theta[cell]]
        pi = [w / sum(weights) for w in weights]
        move = actor_critic.sample(pi, prng.next_double())
        nxt = agent.after(cell, move)
        delta = data["step_reward"] + data["discount"] * value[nxt] - value[cell]
        value[cell] += data["critic_rate"] * delta
        for other in range(4):
            theta[cell][other] += data["actor_rate"] * delta * ((1.0 if other == move else 0.0) - pi[other])
        cell, steps = nxt, steps + 1
    total = agent.actor_critic_episode(data["max_steps"], None)
    assert math.isclose(total, data["step_reward"] * steps, abs_tol=1e-9)
    for c in range(world.size()):
        assert math.isclose(agent.value[c], value[c], rel_tol=1e-6, abs_tol=1e-9)
        for move in range(4):
            assert math.isclose(agent.preference[c][move], theta[c][move], rel_tol=1e-6, abs_tol=1e-9)
    assert agent.value[agent.goal] == 0.0


def test_the_critic_settles_on_the_true_values_of_a_fixed_policy():
    # With the actor frozen the policy stays uniformly random, and the critic is plain TD(0) on it.
    data = dict(lesson_input("game-search/actor-critic", "short-path"), actor_rate=0.0, critic_rate=0.01,
                world={"cells": ["...", "..."]}, start=[0, 0], goal=[1, 2])
    _, world, agent = make_agent(data, seed=3)
    for _ in range(2000):
        agent.actor_critic_episode(400, None)
    mean = [0.0] * world.size()  # a constant step size leaves noise: average it out over later episodes
    for _ in range(2000):
        agent.actor_critic_episode(400, None)
        mean = [m + v / 2000 for m, v in zip(mean, agent.value)]
    # The true values, by sweeping the Bellman equation until it stops changing.
    truth = [0.0] * world.size()
    for _ in range(5000):
        for cell in range(world.size()):
            if cell != agent.goal and not world.is_wall(world.row(cell), world.col(cell)):
                truth[cell] = sum(0.25 * (-1.0 + truth[agent.after(cell, move)]) for move in range(4))
    for cell in range(world.size()):
        assert abs(mean[cell] - truth[cell]) <= 0.08 * abs(truth[cell])


def test_the_lesson_counts_for_actor_critic():
    def short_paths(name: str, method: str) -> int:
        data = lesson_input("game-search/actor-critic", name)
        count = 0
        for seed in range(1, 31):
            t, world, agent = make_agent(data, seed)
            actor_critic.train(agent, method, data["episodes"], data["max_steps"], data["chart_every"],
                               t.plot("chart", [method]), None, t)
            count += 1 if actor_critic.likeliest_path(agent, world, t) == 3 else 0
        return count

    assert short_paths("short-path", "actor-critic") == 30
    assert short_paths("slow-critic", "actor-critic") == 22
    assert short_paths("reinforce", "reinforce") == 19


# -- belief propagation ------------------------------------------------------------------------------


def build_model(data: dict):
    t = Tracer.none()
    arcs = [pair for edge in data["edges"] for pair in ([edge[0], edge[1]], [edge[1], edge[0]])]
    graph = t.graph("model", {"directed": True, "nodes": data["variables"], "edges": arcs})
    return t, belief_propagation.Model(data["evidence"], data["edges"], graph)


def enumerated(data: dict) -> list[float]:
    """P(variable = 1) for every variable, by listing all assignments."""
    n = len(data["evidence"])
    total, ones = 0.0, [0.0] * n
    for values in itertools.product([0, 1], repeat=n):
        weight = math.prod(data["evidence"][i][values[i]] for i in range(n))
        weight *= math.prod(table[values[u]][values[v]] for u, v, table in data["edges"])
        total += weight
        for i in range(n):
            ones[i] += weight * values[i]
    return [one / total for one in ones]


def has_loop(data: dict) -> bool:
    return len(data["edges"]) != len(data["evidence"]) - 1


@given(seeds)
def test_two_sweeps_give_exact_marginals_on_a_tree(seed):
    data = graphical_model(Prng(seed))
    assume(not has_loop(data))
    _, model = build_model(data)
    assert model.is_tree()
    model.collect(0, -1)
    model.distribute(0, -1)
    truth = enumerated(data)
    for i in range(model.count):
        assert math.isclose(model.belief(i)[1], truth[i], abs_tol=1e-9)
        assert math.isclose(model.exact()[i], truth[i], abs_tol=1e-12)
    for message in model.message:
        assert math.isclose(message[0] + message[1], 1.0, abs_tol=1e-12)


@given(seeds)
def test_repeated_rounds_reach_the_same_answer_on_a_tree(seed):
    data = graphical_model(Prng(seed))
    assume(not has_loop(data))
    t, model = build_model(data)
    truth = enumerated(data)
    rounds = belief_propagation.loopy(model, 20, 1e-12, 0, truth[0], t)
    assert 1 <= rounds <= model.count + 1  # a message needs one round per edge it crosses, plus one to see no change
    for i in range(model.count):
        assert math.isclose(model.belief(i)[1], truth[i], abs_tol=1e-9)


@given(seeds)
def test_the_marginals_table_shows_beliefs_and_enumerated_truth(seed):
    data = graphical_model(Prng(seed))
    events = recorded(belief_propagation.run, data)
    truth = enumerated(data)
    shown = {(e["r"], e["c"]): float(e["text"]) for e in events if e["op"] == "grid.text" and e["id"] == "marginals"}
    for i in range(len(truth)):
        assert abs(shown[(i, 2)] - truth[i]) <= 0.0005 + 1e-9
        assert 0.0 <= shown[(i, 1)] <= 1.0
        if not has_loop(data):
            assert abs(shown[(i, 1)] - truth[i]) <= 0.0005 + 1e-9


def test_the_lesson_loops():
    def beliefs(name: str):
        data = lesson_input("machine-learning/belief-propagation", name)
        t, model = build_model(data)
        truth = enumerated(data)
        rounds = belief_propagation.loopy(model, data["max_rounds"], data["tolerance"], 0, truth[0], t)
        return rounds, [round(model.belief(i)[1], 3) for i in range(4)], [round(p, 3) for p in truth]

    assert beliefs("weak-loop") == (4, [0.701, 0.542, 0.516, 0.542], [0.7, 0.542, 0.516, 0.542])
    assert beliefs("strong-loop") == (19, [0.86, 0.835, 0.827, 0.835], [0.7, 0.686, 0.682, 0.686])
