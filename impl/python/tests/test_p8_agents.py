"""Searching, remembering and running agents reliably (tree of thoughts, memory scoring, a streaming
parser, a circuit breaker, idempotency keys, work stealing, leases, the paired bootstrap and sagas),
each checked against an independent model written with ordinary Python or the standard library, or
against the properties that define it."""

import io
import json
import math
from collections import Counter, deque

from hypothesis import given, settings
from hypothesis import strategies as st

from algoviz import Prng, Tracer
from fuzzing.p8_agents import (claims_and_writes, flaky_calls, memories_and_queries, queued_tasks, retried_requests,
                               steps_and_failures, streamed_arguments, two_systems, word_ladder)
from topics.agents import (agent_memory, circuit_breaker, file_leases, idempotency_keys, paired_bootstrap,
                           saga_compensation, streaming_json_parser, tree_of_thoughts, work_stealing)


def recording() -> tuple[Tracer, io.StringIO]:
    out = io.StringIO()
    return Tracer(out), out


def events(out: io.StringIO) -> list[dict]:
    return [json.loads(line) for line in out.getvalue().splitlines()]


def traced(module, input: dict) -> list[dict]:
    t, out = recording()
    module.run(input, t)
    return events(out)


def last_var(trace: list[dict], name: str):
    values = [event["value"] for event in trace if event["op"] == "var" and event["name"] == name]
    return values[-1] if values else None


def notes(trace: list[dict]) -> list[str]:
    return [event["text"] for event in trace if event["op"] == "note"]


def cells(trace: list[dict], id: str) -> dict[tuple[int, int], object]:
    """What every cell of a table shows at the end of the trace."""
    shown: dict[tuple[int, int], object] = {}
    for event in trace:
        if event.get("id") != id:
            continue
        if event["op"] == "grid.set":
            shown[(event["r"], event["c"])] = event["value"]
        elif event["op"] == "grid.text":
            shown[(event["r"], event["c"])] = event["text"]
    return shown


seeds = st.integers(0, 2**32 - 1)


# -- tree of thoughts --------------------------------------------------------------------


def apart(a: str, b: str) -> int:
    return sum(1 for x, y in zip(a, b) if x != y)


def model_beam(words, start, target, width, branch, depth, noise, prng):
    """The search again, with list comprehensions and the library's stable sort."""
    used = {start}
    beam = [(start,)]
    calls = 0
    for _ in range(depth):
        scored = []
        for path in beam:
            calls += 1
            fresh = [w for w in range(len(words)) if w not in used and apart(words[w], words[path[-1]]) == 1][:branch]
            for w in fresh:
                used.add(w)
                calls += 1
                score = 10 * (len(words[w]) - apart(words[w], words[target]))
                if noise > 0:
                    score += prng.next_int(2 * noise + 1) - noise
                if w == target:
                    return list(path) + [w], calls
                scored.append((score, path + (w,)))
        if not scored:
            return [], calls
        beam = [path for _, path in sorted(scored, key=lambda entry: -entry[0])[:width]]
    return [], calls


def run_search(p: dict, width: int, prng: Prng, t: Tracer):
    words = p["words"]
    return tree_of_thoughts.search(t.nodes("tree", "tree"), t, words, words.index(p["start"]), words.index(p["target"]),
                                   width, p["branch"], p["depth"], p["noise"], prng)


@given(seeds)
@settings(deadline=None)
def test_tree_of_thoughts_matches_the_model_and_returns_a_real_ladder(seed):
    p = word_ladder(Prng(seed))
    words = p["words"]
    t, out = recording()
    path, calls = run_search(p, p["width"], Prng(p["seed"]), t)
    assert (path, calls) == model_beam(words, words.index(p["start"]), words.index(p["target"]), p["width"], p["branch"],
                                       p["depth"], p["noise"], Prng(p["seed"]))
    if path:
        assert words[path[0]] == p["start"] and words[path[-1]] == p["target"]
        assert len(path) - 1 <= p["depth"] and len(set(path)) == len(path)
        assert all(apart(words[a], words[b]) == 1 for a, b in zip(path, path[1:]))
    trace = events(out)
    # One call for every state expanded and one for every proposal scored.
    expanded = sum(1 for e in trace if e["op"] == "nodes.mark" and e["state"] == "visited")
    proposed = sum(1 for e in trace if e["op"] == "nodes.add") - 1
    assert calls == expanded + proposed == last_var(trace, "model calls")
    # Never more than `width` states are kept at a level.
    kept = 0
    for e in trace[2:]:  # after the root has been created and marked
        if e["op"] == "var" and e["name"] == "level":
            kept = 0
        elif e["op"] == "nodes.mark" and e["state"] == "active":
            kept += 1
            assert kept <= p["width"]


@given(seeds)
@settings(deadline=None)
def test_a_beam_that_prunes_nothing_is_breadth_first_search(seed):
    p = word_ladder(Prng(seed))
    words = p["words"]
    n = len(words)
    p["branch"], p["noise"] = n, 0
    path, _ = run_search(p, n, Prng(0), Tracer.none())
    distance = {words.index(p["start"]): 0}
    queue = deque(distance)
    while queue:
        u = queue.popleft()
        for v in range(n):
            if v not in distance and apart(words[u], words[v]) == 1:
                distance[v] = distance[u] + 1
                queue.append(v)
    shortest = distance.get(words.index(p["target"]), p["depth"] + 1)  # out of reach if it is not connected
    assert len(path) - 1 == (shortest if shortest <= p["depth"] else -1)


def test_the_presets_show_greedy_failing_and_width_deciding():
    words = ["seep", "step", "seem", "seed", "stop", "stem", "shop", "sled", "feed", "fled", "slid", "slip"]
    puzzle = {"words": words, "start": "seep", "target": "slip", "branch": 3, "depth": 5, "noise": 0}
    assert run_search(puzzle, 1, Prng(1), Tracer.none())[0] == []
    assert run_search(puzzle, 2, Prng(1), Tracer.none())[0] == []
    assert [words[w] for w in run_search(puzzle, 3, Prng(1), Tracer.none())[0]] == ["seep", "seed", "sled", "slid", "slip"]


# -- agent memory ------------------------------------------------------------------------


def model_memory(m: dict):
    """The store as a dictionary of records, with the library's exp, min and sorted."""
    records: dict[int, dict] = {}
    recalls, evictions = [], []
    wr, wi, wl = m["weights"]

    def total(record: dict, now: int, query: list[str]) -> int:
        recent = math.floor(100 * math.exp(-(now - record["used"]) / m["decay"]) + 0.5)
        relevant = 100 * sum(1 for word in query if word in record["keywords"]) // len(query) if query else 0
        return wr * recent + wi * 10 * record["importance"] + wl * relevant

    count = 0
    for event in m["events"]:
        now = event["time"]
        if event["kind"] == "store":
            if len(records) == m["capacity"]:
                loser = min(records, key=lambda r: (total(records[r], now, []), r))
                evictions.append(loser)
                del records[loser]
            records[count] = {"used": now, "importance": event["importance"], "keywords": event["keywords"]}
            count += 1
        else:
            best = sorted(records, key=lambda r: (-total(records[r], now, event["keywords"]), r))[:m["k"]]
            for r in best:
                records[r]["used"] = now
            recalls.append(best)
    return recalls, evictions


@given(seeds)
@settings(deadline=None)
def test_memory_recalls_and_evicts_what_the_model_does(seed):
    m = memories_and_queries(Prng(seed))
    t = Tracer.none()
    table = t.table("memory", [], ["last used", "recency", "importance", "relevance", "total"])
    store = agent_memory.MemoryStore(table, t, m["weights"], m["decay"], m["capacity"])
    recalls, evictions = [], []
    for event in m["events"]:
        if event["kind"] == "store":
            evicted = store.store(event["time"], event["text"], event["importance"], event["keywords"])
            if evicted >= 0:
                evictions.append(evicted)
        else:
            recalls.append(store.recall(event["time"], event["keywords"], m["k"]))
        assert store.count == sum(store.live) <= m["capacity"]
    assert (recalls, evictions) == model_memory(m)
    for recalled in recalls:
        assert len(recalled) == len(set(recalled)) <= m["k"]


@given(st.integers(0, 500), st.integers(1, 60))
def test_recency_is_a_rounded_exponential_decay(age, decay):
    value = agent_memory.recency(age, decay)
    assert abs(value - 100 * math.exp(-age / decay)) <= 0.5 + 1e-9
    assert agent_memory.recency(0, decay) == 100 and value >= agent_memory.recency(age + 1, decay)


def test_keyword_overlap_is_the_share_of_the_query_found():
    assert agent_memory.keyword_overlap(["food", "dinner", "allergy"], ["food", "allergy", "health"]) == 66
    assert agent_memory.keyword_overlap([], ["food"]) == 0
    assert agent_memory.keyword_overlap(["music"], ["music"]) == 100


# -- the streaming parser ----------------------------------------------------------------


class Cut(Exception):
    """The text ran out in the middle of a value."""


class Bad(Exception):
    """A character that cannot continue any JSON object; args[0] is its position."""


def reference_parse(text: str):
    """A recursive-descent JSON reader, as unlike the state machine as it can be made. Return the
    top-level fields with the text of their values; raise Cut or Bad."""
    pos = 0

    def peek() -> str:
        if pos >= len(text):
            raise Cut()
        return text[pos]

    def space() -> None:
        nonlocal pos
        while pos < len(text) and text[pos] in " \t\n\r":
            pos += 1

    def expect(chars: str) -> str:
        nonlocal pos
        if peek() not in chars:
            raise Bad(pos)
        pos += 1
        return text[pos - 1]

    def string() -> None:
        nonlocal pos
        expect("\"")
        while True:
            ch = peek()
            if ch < " ":
                raise Bad(pos)
            pos += 1
            if ch == "\"":
                return
            if ch == "\\":
                if expect("\"\\/bfnrtu") == "u":
                    for _ in range(4):
                        expect("0123456789abcdefABCDEF")

    def digits() -> None:
        nonlocal pos
        expect("0123456789")
        while pos < len(text) and text[pos].isdigit():
            pos += 1

    def number() -> None:
        nonlocal pos
        if peek() == "-":
            pos += 1
        if expect("0123456789") != "0":
            while pos < len(text) and text[pos].isdigit():
                pos += 1
        if pos < len(text) and text[pos] == ".":
            pos += 1
            digits()
        if pos < len(text) and text[pos] in "eE":
            pos += 1
            if peek() in "+-":
                pos += 1
            digits()
        if pos >= len(text):
            raise Cut()  # more digits might follow

    def value() -> None:
        nonlocal pos
        space()
        ch = peek()
        if ch == "\"":
            string()
        elif ch == "{":
            members(None)
        elif ch == "[":
            pos += 1
            space()
            if peek() == "]":
                pos += 1
                return
            while True:
                value()
                space()
                if expect(",]") == "]":
                    return
        elif ch in "tfn":
            for letter in {"t": "true", "f": "false", "n": "null"}[ch]:
                expect(letter)
        elif ch == "-" or ch.isdigit():
            number()
        else:
            raise Bad(pos)

    def members(found: dict | None) -> None:
        nonlocal pos
        expect("{")
        space()
        if peek() == "}":
            pos += 1
            return
        while True:
            space()
            start = pos
            string()
            key = text[start + 1:pos - 1]
            space()
            expect(":")
            space()
            start = pos
            if found is not None:
                peek()
                found.pop(key, None)  # a key sent twice: the earlier value is dropped once the later one starts
            value()
            if found is not None:
                found[key] = text[start:pos]
            space()
            if expect(",}") == "}":
                return

    fields: dict[str, str] = {}
    try:
        space()
        members(fields)
        space()
        if pos < len(text):
            raise Bad(pos)
    except Cut:
        return "cut off", fields, -1
    except Bad as bad:
        return "malformed", fields, bad.args[0]
    return "complete", fields, -1


def parse(fragments: list[str], fields: list[str]):
    outcome, names, values, bad = streaming_json_parser.parse_stream(fragments, fields, Tracer.none())
    return outcome, {name: value for name, value in zip(names, values) if value != ""}, bad, names


@given(seeds)
@settings(deadline=None, max_examples=400)
def test_parser_agrees_with_recursive_descent_on_outcome_fields_and_position(seed):
    s = streamed_arguments(Prng(seed))
    text = "".join(s["fragments"])
    outcome, fields, bad, names = parse(s["fragments"], s["fields"])
    assert (outcome, fields, bad) == reference_parse(text)
    assert names[:len(s["fields"])] == s["fields"] and len(set(names)) == len(names)
    # The library agrees on what is valid, and on every value handed out as complete.
    try:
        whole = json.loads(text)
    except json.JSONDecodeError:
        whole = None
    assert (outcome == "complete") == isinstance(whole, dict)
    if outcome == "complete":
        # (The parser keeps a key as it was written; the library decodes its escapes.)
        assert {json.loads(f"\"{name}\""): json.loads(value) for name, value in fields.items()} == whole
    for value in fields.values():
        json.loads(value)


@given(seeds, st.lists(st.integers(1, 9), max_size=30))
@settings(deadline=None)
def test_the_result_does_not_depend_on_where_the_stream_is_cut(seed, sizes):
    s = streamed_arguments(Prng(seed))
    text = "".join(s["fragments"])
    pieces, rest = [], text
    for size in sizes:
        if rest:
            pieces.append(rest[:size])
            rest = rest[size:]
    if rest:
        pieces.append(rest)
    assert parse(pieces, s["fields"]) == parse(s["fragments"], s["fields"]) == parse(list(text), s["fields"])


def test_a_number_is_not_complete_until_something_follows_it():
    assert parse(["{\"line\": 12"], ["line"])[:2] == ("cut off", {})
    assert parse(["{\"line\": 12", " "], ["line"])[:2] == ("cut off", {"line": "12"})
    assert parse(["{\"line\": 1", "2}"], ["line"])[:2] == ("complete", {"line": "12"})
    assert parse(["{\"ok\": tru"], ["ok"])[:2] == ("cut off", {})
    assert parse(["{\"ok\": true"], ["ok"])[:2] == ("cut off", {"ok": "true"})


def test_malformed_input_is_rejected_at_the_exact_character():
    assert parse(["{\"path\": \"a.py\",", " \"force\": Tr", "ue}"], ["path", "force"])[:3] == ("malformed", {"path": "\"a.py\""}, 26)
    assert parse(["{\"a\": 1,}"], ["a"])[:3] == ("malformed", {"a": "1"}, 8)
    assert parse(["{\"a\": 01}"], ["a"])[:3] == ("malformed", {"a": "0"}, 7)  # the 0 was whole; the 1 is the error
    assert parse(["{\"a\": \"x\ny\"}"], ["a"])[:3] == ("malformed", {}, 8)
    assert parse(["{'a': 1}"], ["a"])[:3] == ("malformed", {}, 1)
    assert parse(["{} x"], [])[:3] == ("malformed", {}, 3)
    assert parse(["[1]"], [])[:3] == ("malformed", {}, 0)


# -- circuit breaker ---------------------------------------------------------------------

NEXT_STATE = {("closed", "ok"): "closed", ("closed", "fail"): "closed", ("closed", "trip"): "open",
              ("half-open", "ok"): "closed", ("half-open", "fail"): "open"}


def model_breaker(c: dict) -> list[str]:
    """The breaker as a transition table, with the tool's answers worked out by the same rule."""
    prng = Prng(c["seed"])
    state, failures, opened = "closed", 0, 0
    outcomes = []
    for step, up in enumerate(c["health"]):
        if c["threshold"] > 0 and state == "open":
            if step - opened <= c["cooldown"]:
                outcomes.append("fast")
                continue
            state = "half-open"
        ok = up == 1 and not (c["flake"] > 0 and prng.next_int(100) < c["flake"])
        outcomes.append("ok" if ok else "fail")
        if c["threshold"] == 0:
            continue
        failures = 0 if ok else failures + 1
        result = "ok" if ok else "trip" if state == "closed" and failures >= c["threshold"] else "fail"
        state = NEXT_STATE[(state, result)]
        if state == "open":
            opened = step
    return outcomes


@given(seeds)
@settings(deadline=None)
def test_breaker_matches_the_transition_table(seed):
    c = flaky_calls(Prng(seed))
    trace = traced(circuit_breaker, c)
    shown = cells(trace, "calls")
    steps = len(c["health"])
    outcomes = [shown[(circuit_breaker.CALL, step)] for step in range(steps)]
    assert outcomes == model_breaker(c)
    assert last_var(trace, "calls that reached the tool") == steps - outcomes.count("fast")
    assert last_var(trace, "time spent waiting") == c["timeout"] * outcomes.count("fail")
    if c["threshold"] == 0:
        assert "fast" not in outcomes and last_var(trace, "breaker") is None
        return
    # With a cool-down, the tool never sees more than `threshold` failed calls in consecutive steps:
    # the breaker opens and the next call is turned away.
    longest = max(len(run) for run in "".join("f" if outcome == "fail" else "." for outcome in outcomes).split("."))
    assert longest <= c["threshold"] or c["cooldown"] == 0


@given(st.integers(1, 5), st.integers(0, 6), st.integers(1, 40))
def test_a_dead_tool_is_called_once_per_cool_down_after_the_breaker_opens(threshold, cooldown, steps):
    c = {"health": [0] * steps, "threshold": threshold, "cooldown": cooldown, "timeout": 1, "flake": 0, "seed": 0}
    outcomes = model_breaker(c)
    shown = cells(traced(circuit_breaker, c), "calls")
    assert [shown[(circuit_breaker.CALL, step)] for step in range(steps)] == outcomes
    reached = [step for step, outcome in enumerate(outcomes) if outcome == "fail"]
    assert reached == list(range(min(threshold, steps))) + list(range(threshold + cooldown, steps, cooldown + 1))


# -- idempotency keys --------------------------------------------------------------------


def model_server(r: dict):
    """The server with a dictionary for its keys."""
    stored: dict[str, tuple[int, int, int]] = {}
    ledger, replies = [], []
    for a in r["attempts"]:
        now, key = a["time"], a["key"]
        if key in stored and stored[key][2] + r["ttl"] <= now:
            del stored[key]
        if key == "" or key not in stored:
            receipt = 101 + len(ledger)
            ledger.append((a["op"], a["amount"], now, receipt))
            if key != "":
                stored[key] = (a["amount"], receipt, now + r["work"])
            replies.append(("act", receipt, now + r["work"]))
        elif stored[key][0] != a["amount"]:
            replies.append(("clash", 0, now))
        elif now < stored[key][2]:
            replies.append(("wait", stored[key][1], stored[key][2]))
        else:
            replies.append(("same", stored[key][1], now))
    return replies, ledger


def run_server(r: dict):
    t = Tracer.none()
    keys = t.table("key table", [], ["amount", "receipt", "expires"])
    ledger = t.table("ledger", [], ["amount", "time", "receipt"])
    server = idempotency_keys.Server(keys, ledger, t, r["work"], r["ttl"])
    replies = [server.handle(a["time"], a["op"], a["key"], a["amount"]) for a in r["attempts"]]
    rows = [(server.charges[row], ledger.value(row, 0), ledger.value(row, 1), ledger.value(row, 2))
            for row in range(ledger.rows())]
    return replies, rows, server


@given(seeds)
@settings(deadline=None)
def test_server_matches_the_dictionary_model(seed):
    r = retried_requests(Prng(seed))
    replies, ledger, server = run_server(r)
    assert (replies, ledger) == model_server(r)
    assert server.charged == sum(amount for _, amount, _, _ in ledger)
    assert len(ledger) == sum(1 for did, _, _ in replies if did == "act")


@given(seeds, st.booleans())
@settings(deadline=None)
def test_a_key_of_its_own_that_never_expires_makes_every_operation_happen_once(seed, keyed):
    r = retried_requests(Prng(seed))
    amounts: dict[int, int] = {}
    for a in r["attempts"]:  # one key and one amount per operation, as a correct client sends
        a["key"] = f"key-{a['op']}" if keyed else ""
        a["amount"] = amounts.setdefault(a["op"], a["amount"])
    r["ttl"] = 10_000
    replies, ledger, _ = run_server(r)
    charged = Counter(op for op, _, _, _ in ledger)
    attempted = Counter(a["op"] for a in r["attempts"])
    assert charged == ({op: 1 for op in attempted} if keyed else attempted)
    if keyed:  # every retry gets the receipt of the first attempt
        first = {}
        for a, (_, receipt, replied) in zip(r["attempts"], replies):
            assert first.setdefault(a["op"], receipt) == receipt and replied >= a["time"]


# -- work stealing -----------------------------------------------------------------------


def shared_queue_model(w: dict) -> int:
    """One queue for all, written with start and end times, not unit steps."""
    workers = len(w["queues"])
    queue = deque(task for tasks in w["queues"] for task in tasks)
    busy_until = [0] * workers
    holds = [-1] * workers
    time, left = 0, len(queue)
    while left > 0:
        for worker in range(workers):
            if holds[worker] < 0 and queue:
                holds[worker] = queue.popleft()
                busy_until[worker] = time + w["durations"][holds[worker]]
        time = min(busy_until[worker] for worker in range(workers) if holds[worker] >= 0)
        for worker in range(workers):
            if holds[worker] >= 0 and busy_until[worker] == time:
                queue.extend(w["spawns"][holds[worker]])
                left += len(w["spawns"][holds[worker]]) - 1
                holds[worker] = -1
    return time


@given(seeds)
@settings(deadline=None)
def test_every_task_runs_once_for_its_duration_after_its_spawner(seed):
    w = queued_tasks(Prng(seed))
    durations, spawns = w["durations"], w["spawns"]
    workers, count = len(w["queues"]), len(durations)
    trace = traced(work_stealing, w)
    finish = cells(trace, "finish time")
    timeline = cells(trace, "timeline")
    ran: dict[int, list[tuple[int, int]]] = {}
    for (worker, time), task in timeline.items():
        ran.setdefault(task - 1, []).append((time, worker))
    assert sorted(ran) == list(range(count))
    for task, slots in ran.items():
        slots.sort()
        assert len(slots) == durations[task] and len({worker for _, worker in slots}) == 1  # one worker, no gaps
        assert [time for time, _ in slots] == list(range(slots[0][0], slots[0][0] + durations[task]))
        for child in spawns[task]:
            assert min(ran[child])[0] > slots[-1][0]
    assert finish[(0, 0)] == 1 + max(time for (_, time) in timeline)
    # Bounds no schedule can beat, and one any work-conserving schedule meets.
    longest = [0] * count
    for task in range(count - 1, -1, -1):
        longest[task] = durations[task] + max((longest[child] for child in spawns[task]), default=0)
    floor = max(-(-sum(durations) // workers), max(longest[task] for tasks in w["queues"] for task in tasks))
    assert floor <= finish[(0, 0)] <= sum(durations)
    # Without stealing each worker does its own tasks and all they spawn, back to back.
    family = [0] * count
    for task in range(count - 1, -1, -1):
        family[task] = durations[task] + sum(family[child] for child in spawns[task])
    assert finish[(1, 0)] == max(sum(family[task] for task in tasks) for tasks in w["queues"])
    assert finish[(2, 0)] == shared_queue_model(w)
    assert floor <= finish[(2, 0)] <= sum(durations)
    # A worker steals only when its own queue is empty, so a single worker never does.
    steals = last_var(trace, "steals")
    stolen = sum(1 for e in trace if e["op"] == "grid.get" and e["id"] == "queues")
    assert steals == stolen and (workers > 1 or steals == 0)


def test_stealing_spreads_a_single_full_queue():
    w = {"durations": [2] * 8, "spawns": [[] for _ in range(8)], "queues": [list(range(8)), [], [], []], "seed": 5}
    assert work_stealing.dry_run(w, "none")[0] == 16
    finish, steals, _ = work_stealing.dry_run(w, "steal")
    assert finish <= 8 and steals >= 3
    assert work_stealing.dry_run(w, "shared")[0] == 4


# -- file leases -------------------------------------------------------------------------


def run_leases(f: dict):
    t, out = recording()
    file_leases.run(f, t)
    return events(out)


@given(seeds)
@settings(deadline=None)
def test_leases_are_exclusive_and_fencing_loses_no_update(seed):
    f = claims_and_writes(Prng(seed))
    trace = run_leases(f)
    rows = [e for e in trace if e["op"] == "grid.new" and e["id"] == "timeline"][0]["row_labels"]
    files, ttl = f["files"], f["ttl"]
    # Read the timeline back in the order it was written: what each agent was shown, and when.
    shown = []
    pending = None
    for e in trace:
        if e.get("id") != "timeline":
            continue
        if e["op"] == "grid.text":
            agent, name = rows[e["r"]].split(": ")
            pending = [e["c"], agent, files.index(name), e["text"], ""]
            shown.append(pending)
        elif e["op"] == "grid.mark":
            pending[4] = e["state"]
    for file in range(len(files)):
        holder, expires, grants = None, 0, 0
        for time, agent, where, text, state in shown:
            if where != file:
                continue
            if text == "get":
                # Granted only when free: never held, released, or run out.
                assert holder is None or time >= expires
                holder, expires, grants = agent, time + ttl, grants + 1
            elif text == "hb" and state != "rejected":
                assert holder == agent and time < expires
                expires = time + ttl
            elif text == "exp":
                assert holder == agent and time == expires
                holder = None
            elif text == "rel" and holder == agent:
                holder = None
            elif text == "wait":
                assert holder is not None and holder != agent
        assert cells(trace, "files")[(file, file_leases.FENCING)] == grants
    # The store: an accepted write adds its amount to what the writer last saw.
    # Every write of the script left one entry, in order: taken, rejected, or not sent at all.
    writes = [e for e in f["events"] if e["action"] == "write"]
    answers = [entry for entry in shown if entry[3] in ("wr", "skip")]
    assert [(e["time"], f["agents"][e["agent"]], e["file"]) for e in writes] == [tuple(entry[:3]) for entry in answers]
    accepted = [(e["time"], e["agent"], e["file"], e["add"]) for e, entry in zip(writes, answers) if entry[4] == "done"]
    lost = sum(1 for e in trace if e["op"] == "grid.mark" and e["id"] == "files" and e["state"] == "target")
    if f["fencing"]:
        assert lost == 0
        for file in range(len(files)):
            total = f["content"][file] + sum(add for _, _, where, add in accepted if where == file)
            assert cells(trace, "files")[(file, file_leases.CONTENT)] == total
    else:
        assert not any("rejects the stale write" in note for note in notes(trace))


def paused_owner(fencing: bool) -> dict:
    def e(time, agent, action, add=0):
        return {"time": time, "agent": agent, "file": 0, "action": action, "add": add}
    return {"agents": ["A", "B"], "files": ["main.py"], "content": [10], "ttl": 5, "fencing": fencing, "until": 15,
            "events": [e(0, 0, "claim"), e(2, 0, "renew"), e(5, 1, "claim"), e(8, 1, "write", 5), e(9, 1, "renew"),
                       e(10, 0, "write", 3), e(11, 0, "claim"), e(12, 1, "release"), e(13, 0, "write", 3),
                       e(14, 0, "release")]}


def test_a_stale_write_is_rejected_with_fencing_and_loses_an_update_without():
    fenced = run_leases(paused_owner(True))
    assert cells(fenced, "files")[(0, file_leases.CONTENT)] == 10 + 5 + 3
    assert any("rejects the stale write" in note for note in notes(fenced))
    unfenced = run_leases(paused_owner(False))
    assert cells(unfenced, "files")[(0, file_leases.CONTENT)] == 10 + 3 + 3  # B's 5 was overwritten
    assert any("1 update was lost" in note for note in notes(unfenced))
    for trace in (fenced, unfenced):
        assert cells(trace, "files")[(0, file_leases.FENCING)] == 3  # A, then B at the expiry, then A again


# -- paired bootstrap --------------------------------------------------------------------


def run_bootstrap(b: dict, a: list[int], other: list[int], prng: Prng):
    t, out = recording()
    bars = t.array("differences", [0] * paired_bootstrap.BINS)
    outcomes = t.table("outcomes", ["", "", "", ""], ["tasks", "drawn"])
    result = paired_bootstrap.bootstrap(a, other, b["paired"], b["resamples"], b["low"], b["bin"], prng, bars, outcomes, t)
    return result, bars.to_list()


@given(seeds)
@settings(deadline=None)
def test_bootstrap_matches_a_replay_with_sorted_differences(seed):
    b = two_systems(Prng(seed))
    n, resamples = b["tasks"], b["resamples"]
    prng = Prng(b["seed"])
    a, other = paired_bootstrap.make_outcomes(n, b["skill_a"], b["skill_b"], b["luck"], prng)
    assert set(a) | set(other) <= {0, 1} and len(a) == len(other) == n
    counts = paired_bootstrap.count_outcomes(a, other, b["paired"])
    assert paired_bootstrap.difference(counts, b["paired"]) == sum(a) - sum(other)
    assert sum(counts) == (n if b["paired"] else 2 * n)
    replay = Prng(b["seed"])
    for _ in range(3 * n):
        replay.next_u64()
    differences = []
    for _ in range(resamples):
        if b["paired"]:
            picks = [replay.next_int(n) for _ in range(n)]
            differences.append(sum(a[i] for i in picks) - sum(other[i] for i in picks))
        else:
            picks = [(replay.next_int(n), replay.next_int(n)) for _ in range(n)]
            differences.append(sum(a[i] for i, _ in picks) - sum(other[j] for _, j in picks))
    (lower, upper, ahead, level), heights = run_bootstrap(b, a, other, prng)
    ordered = sorted(differences)
    skip = resamples * 25 // 1000
    assert (lower, upper) == (ordered[skip], ordered[resamples - 1 - skip])
    assert ahead == sum(1 for d in differences if d > 0) and level == differences.count(0)
    low, width = b["low"], b["bin"]
    last = paired_bootstrap.BINS - 1
    bins = Counter(min(max((d - low) // width, 0), last) for d in differences)
    assert heights == [bins[k] for k in range(last + 1)] and sum(heights) == resamples
    # The bar of zero is centred on it: as many differences below zero as above share its bar.
    zero = paired_bootstrap.bin_of(0, low, width)
    assert all(paired_bootstrap.bin_of(d, low, width) == zero for d in range(-(width // 2), width // 2 + 1))
    assert zero == last or paired_bootstrap.bin_of(width // 2 + 1, low, width) == zero + 1


@given(seeds, st.integers(1, 40))
@settings(deadline=None)
def test_a_system_compared_with_itself_never_differs_when_paired(seed, n):
    prng = Prng(seed)
    a = [prng.next_int(2) for _ in range(n)]
    b = {"paired": True, "resamples": 50, "low": -10, "bin": 1}
    (lower, upper, ahead, level), heights = run_bootstrap(b, a, a, prng)
    assert (lower, upper, ahead, level) == (0, 0, 0, 50) and heights[10] == 50


def test_pairing_narrows_the_interval_when_outcomes_go_together():
    paired_width = unpaired_width = 0
    for seed in range(20):
        prng = Prng(seed)
        a, other = paired_bootstrap.make_outcomes(100, 60, 50, 10, prng)
        for paired in (True, False):
            b = {"paired": paired, "resamples": 200, "low": -25, "bin": 3}
            (lower, upper, _, _), _ = run_bootstrap(b, a, other, Prng(seed + 100))
            if paired:
                paired_width += upper - lower
            else:
                unpaired_width += upper - lower
    assert paired_width * 3 < unpaired_width * 2


# -- saga --------------------------------------------------------------------------------


def run_saga(s: dict):
    t, out = recording()
    steps = s["steps"]
    names = [step["name"] for step in steps]
    saga = t.table("saga", names, ["state", "effect", "undo tries"])
    log = t.table("log", [], ["result"])
    outcome, effect = saga_compensation.run_saga(saga, log, t, names, [step["undo"] for step in steps],
                                                 [step["undo_fails"] for step in steps], s["fail_at"], s["max_tries"])
    return outcome, effect, events(out)


@given(seeds)
@settings(deadline=None)
def test_saga_undoes_completed_steps_in_reverse_and_reports_what_stays(seed):
    s = steps_and_failures(Prng(seed))
    steps, fail_at, max_tries = s["steps"], s["fail_at"], s["max_tries"]
    n = len(steps)
    outcome, effect, trace = run_saga(s)
    log = [e["label"] for e in trace if e["op"] == "grid.add_row" and e["id"] == "log"]
    results = [e["text"] for e in trace if e["op"] == "grid.text" and e["id"] == "log"]
    assert len(log) == len(results)
    if fail_at < 0:
        assert (outcome, effect) == ("completed", [1] * n)
        assert log == [step["name"] for step in steps] and results == ["ok"] * n
        return
    # Forward: the steps before the failure, then the failure; nothing after it ran.
    assert log[:fail_at + 1] == [step["name"] for step in steps[:fail_at + 1]]
    assert results[:fail_at + 1] == ["ok"] * fail_at + ["fail"]
    assert effect[fail_at:] == [0] * (n - fail_at)
    # Backward: every step that has a compensation, last first, each retried until it reports
    # success or the saga gives up.
    expected_log, expected_results, expected_effect, clean = [], [], [0] * n, True
    for k in range(fail_at - 1, -1, -1):
        step = steps[k]
        if step["undo"] == "":
            expected_effect[k], clean = 1, False
            continue
        fates = (step["undo_fails"] + ["ok"] * max_tries)[:max_tries]
        used = fates[:fates.index("ok") + 1] if "ok" in fates else fates
        expected_log += [f"undo: {step['undo']}"] * len(used)
        expected_results += [{"error": "fail", "lost": "lost", "ok": "ok"}[fate] for fate in used]
        expected_effect[k] = 0 if any(fate != "error" for fate in used) else 1
        clean = clean and used[-1] == "ok"
    assert log[fail_at + 1:] == expected_log and results[fail_at + 1:] == expected_results
    assert effect == expected_effect
    assert outcome == ("compensated" if clean else "inconsistent")
    if outcome == "compensated":
        assert effect == [0] * n


def test_an_irreversible_step_is_harmless_only_at_the_end():
    def step(name, undo):
        return {"name": name, "undo": undo, "undo_fails": []}
    last = {"steps": [step("branch", "delete branch"), step("ticket", "reopen ticket"), step("email", "")],
            "fail_at": 1, "max_tries": 3}
    assert run_saga(last)[:2] == ("compensated", [0, 0, 0])
    early = {"steps": [step("branch", "delete branch"), step("email", ""), step("ticket", "reopen ticket")],
             "fail_at": 2, "max_tries": 3}
    assert run_saga(early)[:2] == ("inconsistent", [0, 1, 0])
