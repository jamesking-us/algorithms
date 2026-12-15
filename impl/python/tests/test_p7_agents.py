"""The agent loop and the workflows built around it (chaining, routing, voting, orchestration, the
evaluator loop, the task list, durable execution and the merge queue), each checked against an
independent model written with ordinary Python, or against the properties that define it."""

import io
import json
import re
from collections import Counter, deque
from math import comb

from hypothesis import given, settings
from hypothesis import strategies as st

from algoviz import Prng, Tracer
from fuzzing.p7_agents import (branches_to_merge, chain_of_steps, draft_and_rules, lead_and_workers, requests_to_route,
                               scripted_agent, tasks_and_agents, votes_or_sections, workflow_with_crashes)
from topics.agents import (agent_loop, durable_execution, evaluator_optimizer, merge_queue, orchestrator_workers,
                           prompt_chaining, routing, self_consistency_voting, task_graph_scheduling)


def recording() -> tuple[Tracer, io.StringIO]:
    out = io.StringIO()
    return Tracer(out), out


def events(out: io.StringIO) -> list[dict]:
    return [json.loads(line) for line in out.getvalue().splitlines()]


def last_var(trace: list[dict], name: str):
    values = [event["value"] for event in trace if event["op"] == "var" and event["name"] == name]
    return values[-1] if values else None


seeds = st.integers(0, 2**32 - 1)


# -- the agent loop ----------------------------------------------------------------------


def model_agent(task, files, rules, max_turns, repeat_limit):
    """The loop written again with pattern matching and regular expressions."""
    def fill(word, seen):
        if re.fullmatch(r"\$[1-9]", word):
            return seen[int(word[1]) - 1] if int(word[1]) <= len(seen) else "?"
        return word

    def run_tool(call):
        match call:
            case ["search", word]:
                return " ".join(name for name, content in files if word in content.split()) or "no match"
            case ["read", name]:
                return next((content for other, content in files if other == name), "no such file")
            case ["add", a, b]:
                if re.fullmatch(r"[0-9]{1,6}", a) and re.fullmatch(r"[0-9]{1,6}", b):
                    return str(int(a) + int(b))
                return "not a number"
        return "no such tool"

    messages = [("user", task)]
    after, seen = "user", task.split()
    history = []
    for turn in range(1, max_turns + 1):
        rule = next((r for r in rules if r["after"] == after and (r["has"] == "" or r["has"] in seen)), None)
        if rule is None or not rule["calls"]:
            answer = "I do not know" if rule is None else " ".join(fill(word, seen) for word in rule["answer"].split())
            return "answered", answer, turn, messages + [("model", answer)]
        calls = [[fill(word, seen) for word in call] for call in rule["calls"]]
        results = [run_tool(call) for call in calls]
        messages.append(("model", "; ".join(" ".join(call) for call in calls)))
        messages.extend(("tool", result) for result in results)
        history.append((calls, results))
        if len(history) >= repeat_limit and all(entry == history[-1] for entry in history[-repeat_limit:]):
            return "doom loop", "", turn, messages
        after, seen = calls[-1][0], " ".join(results).split()
    return "max turns", "", max_turns, messages


def run_agent(a: dict, t: Tracer):
    return agent_loop.agent_loop(t, a["task"], [file[0] for file in a["files"]], [file[1] for file in a["files"]],
                                 a["rules"], a["max_turns"], a["repeat_limit"])


@given(seeds)
@settings(deadline=None)
def test_agent_loop_matches_the_model(seed):
    a = scripted_agent(Prng(seed))
    reason, answer, turns, messages = run_agent(a, Tracer.none())
    assert (reason, answer, turns, messages) == model_agent(a["task"], a["files"], a["rules"], a["max_turns"], a["repeat_limit"])


@given(seeds)
@settings(deadline=None)
def test_agent_loop_stops_and_counts_tokens(seed):
    a = scripted_agent(Prng(seed))
    t, out = recording()
    reason, answer, turns, messages = run_agent(a, t)
    trace = events(out)
    assert 1 <= turns <= a["max_turns"]
    assert [role for role, _ in messages].count("model") == turns  # one model call a turn
    assert messages[0] == ("user", a["task"])
    assert (messages[-1][0] == "model") == (reason == "answered")  # only a final answer ends on the model
    assert (answer != "") == (reason == "answered")
    # The context is the whole transcript, and every model call reads all of it again.
    sizes = [len(content.split()) for _, content in messages]
    assert last_var(trace, "context tokens") == sum(sizes)
    assert last_var(trace, "tokens read") == sum(sum(sizes[:i]) for i, (role, _) in enumerate(messages) if role == "model")
    # The transcript on screen is the transcript returned.
    rows = [event["label"] for event in trace if event["op"] == "grid.add_row" and event["id"] == "transcript"]
    assert rows == [f"{i + 1}: {content}" for i, (_, content) in enumerate(messages)]


@given(seeds, st.integers(1, 6), st.integers(2, 4))
@settings(deadline=None)
def test_a_model_that_never_answers_is_always_stopped(seed, max_turns, repeat_limit):
    prng = Prng(seed)
    word = ["stock", "order", "late"][prng.next_int(3)]
    rules = [{"after": "user", "has": "", "calls": [["search", word]], "answer": ""},
             {"after": "search", "has": "", "calls": [["search", word]], "answer": ""}]
    reason, answer, turns, _ = agent_loop.agent_loop(Tracer.none(), "find it", ["a.txt"], ["stock is late"], rules, max_turns,
                                                     repeat_limit)
    # The same call gives the same result every turn: whichever guard is tighter fires.
    assert answer == ""
    assert (reason, turns) == (("doom loop", repeat_limit) if repeat_limit <= max_turns else ("max turns", max_turns))


# -- prompt chaining ---------------------------------------------------------------------


def model_chain(text: str, steps: list[dict]) -> tuple[int, str, int]:
    """The chain as a table of functions on word lists."""
    apply = {
        "first": lambda words, s: words[: s["n"]],
        "upper": lambda words, s: " ".join(words).upper().split(),
        "append": lambda words, s: words + s["text"].split(),
        "drop": lambda words, s: list(filter(lambda word: word != s["text"], words)),
        "swap": lambda words, s: " ".join(s["to"] if word == s["text"] else word for word in words).split(),
    }
    check = {
        "max": lambda words, s: len(words) <= s["gate_n"],
        "min": lambda words, s: len(words) >= s["gate_n"],
        "has": lambda words, s: words.count(s["gate_word"]) > 0,
        "lacks": lambda words, s: words.count(s["gate_word"]) == 0,
        "none": lambda words, s: True,
    }
    words = text.split()
    tokens = 0
    for k, step in enumerate(steps):
        tokens += len(words)
        words = apply[step["op"]](words, step)
        tokens += len(words)
        if not check[step["gate"]](words, step):
            return k + 1, " ".join(words), tokens
    return 0, " ".join(words), tokens


@given(seeds)
@settings(deadline=None)
def test_chain_matches_the_model_and_stops_at_the_first_failed_gate(seed):
    c = chain_of_steps(Prng(seed))
    t, out = recording()
    g = t.graph("chain", c["graph"])
    data = t.text("data", c["text"])
    calls = t.table("calls", [], ["in", "out", "gate"])
    stopped, text, tokens = prompt_chaining.prompt_chain(g, data, calls, t, c["steps"])
    assert (stopped, text, tokens) == model_chain(c["text"], c["steps"])
    assert data.to_string() == text
    trace = events(out)
    # No step after a failed gate is called: the table has one row per call made.
    made = stopped if stopped > 0 else len(c["steps"])
    assert calls.rows() == made
    assert last_var(trace, "tokens used") == tokens == sum(calls.value(r, 0) + calls.value(r, 1) for r in range(made))
    reached_output = any(e["op"] == "graph.node" and e["node"] == len(c["steps"]) + 1 for e in trace)
    assert reached_output == (stopped == 0)


# -- routing -----------------------------------------------------------------------------


@given(seeds)
@settings(deadline=None)
def test_routing_matches_a_counting_model(seed):
    r = requests_to_route(Prng(seed))
    t, out = recording()
    g = t.graph("routes", r["graph"])
    routes = len(r["keywords"])
    scores = t.table("scores", [], [g.label(v) for v in range(1, g.size())])
    texts = [request["text"] for request in r["requests"]]
    expected = [request["expected"] for request in r["requests"]]
    chosen, cost = routing.route_requests(g, scores, t, r["keywords"], r["costs"], r["min_score"], texts, expected)
    model = []
    for text in texts:
        counts = Counter(text.split())
        score = [sum(counts[word] for word in set(keywords)) for keywords in r["keywords"]]
        best = max(range(routes), key=lambda k: (score[k], -k))  # the highest count; among equals the earliest
        model.append(best + 1 if score[best] >= max(1, r["min_score"]) else routes + 1)
    assert chosen == model
    assert cost == sum(r["costs"][v] for v in model) == last_var(events(out), "cost")
    for i in range(len(texts)):
        assert [scores.value(i, k) for k in range(routes)] == [routing.keyword_score(texts[i].split(), kw) for kw in r["keywords"]]
    # The misrouted requests are exactly the ones flagged.
    flagged = sum(1 for e in events(out) if e["op"] == "note" and e["text"].startswith("Misrouted"))
    assert flagged == sum(1 for i in range(len(texts)) if model[i] != expected[i])


# -- voting and sectioning ---------------------------------------------------------------


@given(st.lists(st.integers(0, 4), max_size=25))
def test_plurality_is_the_most_common_answer_first_given_among_equals(answers):
    winner = self_consistency_voting.plurality(answers, 5)
    if not answers:
        assert winner == -1
        return
    count = Counter(answers)
    assert count[winner] == max(count.values())
    assert all(count[a] < count[winner] for a in answers[: answers.index(winner)])


@given(seeds)
@settings(deadline=None)
def test_vote_and_chart_match_a_replay_of_the_generator(seed):
    v = votes_or_sections(Prng(seed))
    if "items" in v:
        return
    t, out = recording()
    self_consistency_voting.run(v, t)
    trace = events(out)

    prng = Prng(v["seed"])
    others = [a for a in range(v["options"]) if a != v["truth"]]

    def draw(p: int) -> int:  # one answer, with the wrong ones listed out by weight
        if prng.next_int(100) < p:
            return v["truth"]
        spread = [a for a, weight in zip(others, v["weights"]) for _ in range(weight)]
        return spread[prng.next_int(len(spread))]

    def winner(answers: list[int]) -> int:
        count = Counter(answers)
        return max(answers, key=lambda a: (count[a], -answers.index(a)))

    answers = [draw(v["p"][0]) for _ in range(v["samples"])]
    assert [e["value"] for e in trace if e["op"] == "seq.push_back" and e["id"] == "answers"] == answers
    points = []
    for p in v["p"]:
        for n in v["sizes"]:
            right = sum(1 for _ in range(v["trials"]) if winner([draw(p) for _ in range(n)]) == v["truth"])
            points.append((f"p = {p}%", n, 100.0 * right / v["trials"]))
    assert [(e["series"], e["x"], e["y"]) for e in trace if e["op"] == "plot.add"] == points
    final = [e["state"] for e in trace if e["op"] == "array.mark" and e["state"] in ("done", "rejected")]
    assert final == ["done" if winner(answers) == v["truth"] else "rejected"]


@given(seeds, st.integers(0, 100), st.sampled_from([1, 3, 5, 7, 9]))
@settings(deadline=None, max_examples=25)
def test_measured_accuracy_of_a_two_way_vote_is_the_binomial_tail(seed, p, n):
    trials = 3000
    right = self_consistency_voting.measure(Prng(seed), n, trials, 2, 1, p, [1])
    q = p / 100
    exact = sum(comb(n, k) * q**k * (1 - q) ** (n - k) for k in range(n // 2 + 1, n + 1))
    assert abs(right / trials - exact) < 0.06  # more than six standard deviations
    if p == 100:
        assert right == trials
    if p == 0:
        assert right == 0


@given(st.lists(st.integers(1, 60), min_size=1, max_size=14), st.data())
@settings(deadline=None)
def test_sectioning_covers_every_item_once(items, data):
    workers = data.draw(st.integers(1, len(items)))
    t, out = recording()
    job = t.array("job", items)
    results = t.array("results", [0] * workers)
    total, longest = self_consistency_voting.section(job, results, t)
    parts = [(e["lo"], e["hi"]) for e in events(out) if e["op"] == "array.range" and e["hi"] >= e["lo"]]
    assert len(parts) == workers
    assert [i for lo, hi in parts for i in range(lo, hi + 1)] == list(range(len(items)))  # neighbouring runs, no gap, no overlap
    assert max(hi - lo for lo, hi in parts) - min(hi - lo for lo, hi in parts) <= 1  # as even as the count allows
    assert total == sum(items)
    assert longest == max(sum(items[lo : hi + 1]) for lo, hi in parts)
    assert total <= workers * longest  # side by side is never slower than in turn


# -- orchestrator and workers ------------------------------------------------------------


@given(seeds)
@settings(deadline=None)
def test_context_sizes_match_the_sums(seed):
    o = lead_and_workers(Prng(seed))
    t, out = recording()
    g = t.graph("team", o["graph"])
    table = t.table("context", [g.label(v) for v in range(g.size())] + ["solo agent"], ["tokens"])
    sizes = orchestrator_workers.orchestrate(g, table, t, o["task"], o["window"], o["overhead"], o["subtasks"], o["answer"])
    subtasks = o["subtasks"]
    lead = o["task"] + sum(s["brief"] + s["summary"] for s in subtasks) + o["answer"]
    workers = [o["overhead"] + s["brief"] + sum(s["documents"]) + s["summary"] for s in subtasks]
    solo = o["task"] + sum(sum(s["documents"]) for s in subtasks) + o["answer"]
    assert sizes == [lead] + workers + [solo]
    assert [table.value(r, 0) for r in range(len(sizes))] == sizes
    # The lead never holds a document: its context differs from the solo agent's by briefs and summaries against reading.
    assert solo - lead == sum(sum(s["documents"]) - s["brief"] - s["summary"] for s in subtasks)
    trace = events(out)
    over = sorted(e["r"] for e in trace if e["op"] == "grid.mark" and e["state"] == "rejected")
    assert over == [r for r in range(len(sizes)) if sizes[r] > o["window"]]  # each flagged once, when it crosses
    state = {}
    for e in trace:
        if e["op"] == "graph.node":
            state[e["node"]] = e["state"]
    assert state == {v: "rejected" if sizes[v] > o["window"] else "done" for v in range(len(subtasks) + 1)}


# -- evaluator and optimizer -------------------------------------------------------------


def oracle(rule: dict, text: str) -> bool:
    """One rule, judged with the standard string methods."""
    kind = rule["kind"]
    if kind == "min":
        return len(text) >= rule["n"]
    if kind == "max":
        return len(text) <= rule["n"]
    if kind == "digit":
        return re.search(r"[0-9]", text) is not None
    if kind == "upper":
        return re.match(r"[A-Z]", text) is not None
    if kind == "nospace":
        return text.count(" ") == 0
    if kind == "ends":
        return text.endswith(rule["ch"])
    return text.find(rule["ch"]) < 0


def model_repair(text: str, rule: dict) -> str:
    """The repair for one rule, on an ordinary string."""
    kind = rule["kind"]
    if kind == "min":
        return text.ljust(rule["n"], "x")
    if kind == "max":
        return text[: rule["n"]]
    if kind == "digit":
        return text + "7"
    if kind == "upper":
        return text[0].upper() + text[1:] if re.match(r"[a-z]", text) else "A" + text
    if kind == "nospace":
        return text.replace(" ", "-")
    if kind == "ends":
        return text + rule["ch"]
    return text.replace(rule["ch"], "")


@given(seeds)
@settings(deadline=None)
def test_refine_matches_the_model_and_accepts_only_what_passes(seed):
    e = draft_and_rules(Prng(seed))
    rules, checked, limit = e["rules"], e["checked"], e["feedback_limit"]
    t, _ = recording()
    draft = t.text("draft", e["draft"])
    checks = t.table("checks", [], [evaluator_optimizer.rule_name(rule) for rule in rules])
    accepted, rounds = evaluator_optimizer.refine(draft, checks, t, rules, checked, limit, e["max_rounds"])
    text = e["draft"]
    model_rounds = 0
    while True:
        model_rounds += 1
        failures = [rule for rule in rules[:checked] if not oracle(rule, text)][:limit]
        if not failures or model_rounds == e["max_rounds"]:
            break
        for rule in failures:
            text = model_repair(text, rule)
    assert (draft.to_string(), accepted, rounds) == (text, not failures, model_rounds)
    assert 1 <= rounds <= e["max_rounds"]
    assert accepted == all(oracle(rule, text) for rule in rules[:checked])  # accepted exactly when the checked rules pass
    assert checks.rows() == rounds


@given(seeds, st.text(alphabet="abcxyXY z19.!-", max_size=12))
@settings(deadline=None)
def test_the_grader_agrees_with_the_oracle_and_each_repair_satisfies_its_rule(seed, text):
    for rule in draft_and_rules(Prng(seed))["rules"]:
        assert evaluator_optimizer.passes(rule, text) == oracle(rule, text)
        draft = Tracer.none().text("draft", text)
        evaluator_optimizer.scripted_repair(draft, rule)
        assert oracle(rule, draft.to_string())
        if not oracle(rule, text):
            assert draft.to_string() == model_repair(text, rule)
        elif rule["kind"] in ("min", "max", "nospace", "without"):
            assert draft.to_string() == text  # nothing to repair


# -- task graph and shared task list -----------------------------------------------------


def run_schedule(s: dict, agents: int):
    t, out = recording()
    g = t.graph("tasks", s["graph"])
    board = t.table("board", [g.label(u) for u in range(g.size())], ["state", "agent", "start", "end", "tries"])
    result = task_graph_scheduling.schedule(g, board, t.queue("task list"), t, s["durations"], agents, s["failures"])
    return result, board, events(out)


def longest_chain(s: dict) -> int:
    """The longest path through the graph, a task weighing all its attempts. Edges go from low to high."""
    n = len(s["durations"])
    weight = [s["durations"][u] * (s["failures"][u] + 1) for u in range(n)]
    finish = [0] * n
    for v in range(n):
        finish[v] = weight[v] + max((finish[u] for u, w in s["graph"]["edges"] if w == v), default=0)
    return max(finish)


@given(seeds)
@settings(deadline=None)
def test_schedule_respects_dependencies_and_the_size_of_the_pool(seed):
    s = tasks_and_agents(Prng(seed))
    n, agents = len(s["durations"]), s["agents"]
    (time, start, end), board, trace = run_schedule(s, agents)
    assert time == max(end)
    for u in range(n):
        assert end[u] - start[u] == s["durations"][u]
        assert board.value(u, task_graph_scheduling.TRIES) == s["failures"][u] + 1
        assert 1 <= board.value(u, task_graph_scheduling.AGENT) <= agents
    for u, v in s["graph"]["edges"]:
        assert start[v] >= end[u]  # nothing starts before what it depends on is done
    # Replay the trace: an agent holds one task at a time, and each attempt lasts the task's duration.
    clock = 0
    busy_until = {}
    row = {}
    for e in trace:
        if e["op"] == "var" and e["name"] == "time":
            assert e["value"] >= clock
            clock = e["value"]
        elif e["op"] == "grid.set" and e["id"] == "board" and e["c"] == task_graph_scheduling.AGENT:
            row[e["r"]] = e["value"]
            assert busy_until.get(e["value"], 0) <= clock
            busy_until[e["value"]] = clock + s["durations"][e["r"]]
    assert all(until <= time for until in busy_until.values())
    # Bounds every greedy list schedule meets: no better than the longest chain or the work shared out
    # evenly, and no worse than Graham's bound.
    work = sum(s["durations"][u] * (s["failures"][u] + 1) for u in range(n))
    chain = longest_chain(s)
    assert time >= chain and agents * time >= work
    assert agents * time <= work + (agents - 1) * chain


@given(seeds)
@settings(deadline=None)
def test_one_agent_takes_the_total_and_enough_agents_take_the_longest_chain(seed):
    s = tasks_and_agents(Prng(seed))
    n = len(s["durations"])
    assert task_graph_scheduling.finish_time(s, 1) == sum(s["durations"][u] * (s["failures"][u] + 1) for u in range(n))
    assert task_graph_scheduling.finish_time(s, n) == longest_chain(s)
    times = [task_graph_scheduling.finish_time(s, k) for k in range(1, n + 2)]
    assert times[n] == times[n - 1]  # an agent more than there are tasks changes nothing


# -- durable execution -------------------------------------------------------------------


def run_durable(w: dict, with_log: bool, rewind: bool):
    t, out = recording()
    columns = ["runs", "result", "undone"]
    table = t.table("workflow", w["steps"], columns)
    log = t.table("log", [], ["result"]) if with_log else None
    crashes = w["crashes"]
    result = durable_execution.run_workflow(t, w["steps"], table, log, crashes, w["rewind_after"] if rewind else -1,
                                            w["rewind_to"] if rewind else 0)
    return result, log, events(out)


def strikes(n: int, crashes: list[list], with_log: bool) -> list[list]:
    """The crash points that really strike. A restart resumes at the first step that is not in the log
    (step 0 with no log), and the next crash point strikes only if its step is still to be run."""
    resume = 0
    struck = []
    for step, phase in crashes:
        if step < resume:
            break  # this step is replayed, never run: the crash point, and all after it, wait for ever
        struck.append([step, phase])
        resume = step if with_log else 0
    return struck


@given(seeds)
@settings(deadline=None)
def test_runs_of_each_step_follow_from_the_crashes_that_strike(seed):
    w = workflow_with_crashes(Prng(seed))
    n = len(w["steps"])
    for with_log in (False, True):
        (runs, undone, results), log, trace = run_durable(w, with_log, rewind=False)
        struck = strikes(n, w["crashes"], with_log)
        if with_log:  # a step repeats only if a crash fell between its side effect and its log record
            expected = [1 + struck.count([s, "after"]) for s in range(n)]
        else:  # every crash repeats all that ran before it
            expected = [1 + sum(1 for step, phase in struck if step > s or (step == s and phase == "after")) for s in range(n)]
        assert runs == expected
        assert undone == [0] * n
        assert results == [100 * (s + 1) + runs[s] for s in range(n)]
        assert last_var(trace, "process starts") == 1 + len(struck)
        if with_log:
            assert [log.value(s, 0) for s in range(n)] == results  # the log holds the result of every step, in order


@given(seeds)
@settings(deadline=None)
def test_before_crashes_never_repeat_a_logged_step(seed):
    w = workflow_with_crashes(Prng(seed))
    w["crashes"] = [[step, "before"] for step, _ in w["crashes"]]
    (runs, _, _), _, _ = run_durable(w, with_log=True, rewind=False)
    assert runs == [1] * len(w["steps"])


@given(seeds)
@settings(deadline=None)
def test_rewind_undoes_exactly_the_steps_after_the_checkpoint(seed):
    w = workflow_with_crashes(Prng(seed))
    n = len(w["steps"])
    if w["rewind_after"] < 0:
        w["rewind_after"] = n - 1
        w["rewind_to"] = seed % n
    (runs, undone, results), log, _ = run_durable(w, with_log=True, rewind=True)
    assert undone == [1 if w["rewind_to"] <= s <= w["rewind_after"] else 0 for s in range(n)]
    assert all(runs[s] - undone[s] >= 1 for s in range(n))  # every step's effect stands at the end
    assert results == [100 * (s + 1) + runs[s] for s in range(n)]
    assert [log.value(s, 0) for s in range(n)] == results
    (plain_runs, _, _), _, _ = run_durable({**w, "crashes": []}, with_log=True, rewind=True)
    assert plain_runs == [1 + u for u in undone]  # with no crash, a step runs once more for each time it was undone


# -- merge queue -------------------------------------------------------------------------


def overlap(a: list[list[int]], b: list[list[int]]) -> bool:
    """Do two branches change a line in common? Two ranges of one file meet when each starts before the other ends."""
    return any(f == g and lo <= top and low <= hi for f, lo, hi in a for g, low, top in b)


def model_queue(m: dict) -> tuple[list[int], list[str]]:
    """The queue with interval tests in place of a table of lines."""
    branches = m["branches"]
    n = len(branches)
    waiting = deque(range(1, n + 1))
    base = {b: 0 for b in waiting}
    tries = Counter()
    merged: list[int] = []  # merged[i] made version i + 1 of main
    state = {}
    while waiting:
        b = waiting.popleft()
        branch = branches[b - 1]
        tries[b] += 1
        conflict = any(overlap(branch["changes"], branches[other - 1]["changes"]) for other in merged[base[b] :])
        broken = branch["tests"] != "pass" or (branch["breaks_with"] in merged and tries[b] == 1)
        if not conflict and not broken:
            merged.append(b)
            state[b] = "main"
        elif m["resubmit"] and tries[b] == 1:
            base[b] = len(merged)
            waiting.append(b)
        else:
            state[b] = "out"
    return merged, [state[b] for b in range(1, n + 1)]


def run_queue(m: dict):
    t, out = recording()
    branches = m["branches"]
    main = t.table("main", m["files"], [str(line) for line in range(1, m["lines"] + 1)])
    board = t.table("branches", [f"B{b + 1}" for b in range(len(branches))], ["base", "tries", "state"])
    result = merge_queue.merge_queue(main, board, t.queue("queue"), t.list("merged"), t, m["files"],
                                     [branch["changes"] for branch in branches], [branch["tests"] for branch in branches],
                                     [branch["breaks_with"] for branch in branches], m["resubmit"])
    return result, main, board, events(out)


@given(seeds)
@settings(deadline=None)
def test_merge_queue_matches_the_interval_model(seed):
    m = branches_to_merge(Prng(seed))
    (order, state), main, board, trace = run_queue(m)
    assert (order, state) == model_queue(m)
    branches = m["branches"]
    n = len(branches)
    assert len(order) == len(set(order)) == state.count("main")
    assert all(1 <= board.value(b, merge_queue.TRIES) <= (2 if m["resubmit"] else 1) for b in range(n))
    # Main ends as the merged branches applied in order: each line belongs to the last branch that changed it.
    lines = [[0] * m["lines"] for _ in m["files"]]
    for b in order:
        for file, lo, hi in branches[b - 1]["changes"]:
            lines[file][lo - 1 : hi] = [b] * (hi - lo + 1)
    assert [[main.value(f, c) for c in range(m["lines"])] for f in range(len(m["files"]))] == lines
    assert last_var(trace, "main version") == len(order)
    # A branch with failing tests never reaches main, and tests run only on branches that rebased cleanly.
    assert all(branches[b - 1]["tests"] == "pass" for b in order)
    conflicts = sum(1 for e in trace if e["op"] == "note" and e["text"].startswith("Merge conflict"))
    turns = sum(board.value(b, merge_queue.TRIES) for b in range(n))
    assert (last_var(trace, "test runs") or 0) == turns - conflicts


@given(seeds)
@settings(deadline=None)
def test_without_resubmission_a_branch_merges_iff_it_meets_no_earlier_merged_branch(seed):
    m = branches_to_merge(Prng(seed))
    m["resubmit"] = False
    for branch in m["branches"]:
        branch["tests"], branch["breaks_with"] = "pass", 0
    (order, state), _, _, _ = run_queue(m)
    kept: list[int] = []
    for b in range(1, len(m["branches"]) + 1):
        if not any(overlap(m["branches"][b - 1]["changes"], m["branches"][other - 1]["changes"]) for other in kept):
            kept.append(b)
    assert order == kept
    assert state == ["main" if b in kept else "out" for b in range(1, len(m["branches"]) + 1)]
