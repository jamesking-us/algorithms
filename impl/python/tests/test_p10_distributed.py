"""Quorum replication, PBFT, MapReduce, the contract net, voting rules, capability tokens, HTN planning
and log template mining, each checked against an independent model written with ordinary Python, or
against the properties that define it."""

import io
import json
from collections import Counter, deque

from hypothesis import given, settings
from hypothesis import strategies as st

from algoviz import Prng, Tracer
from fuzzing.p10_distributed import (ballots, contract_tasks, log_lines, mapreduce_job, pbft_replicas, quorum_script,
                                     token, town)
from topics.agents import capability_tokens, contract_net, voting_rules
from topics.developer_tools import log_template_mining
from topics.game_search import htn_planning
from topics.systems import mapreduce, pbft, quorum_replication


def recording() -> tuple[Tracer, io.StringIO]:
    out = io.StringIO()
    return Tracer(out), out


def events(out: io.StringIO) -> list[dict]:
    return [json.loads(line) for line in out.getvalue().splitlines()]


def var_values(trace: list[dict], name: str) -> list:
    return [event["value"] for event in trace if event["op"] == "var" and event["name"] == name]


def notes(trace: list[dict]) -> list[str]:
    return [event["text"] for event in trace if event["op"] == "note"]


def fnv(text: str) -> int:
    """32-bit FNV-1a over the bytes of the text, written again from its definition."""
    h = 0x811C9DC5
    for byte in text.encode("ascii"):
        h = ((h ^ byte) * 0x01000193) % (1 << 32)
    return h


seeds = st.integers(0, 2**32 - 1)


# -- quorum replication -------------------------------------------------------------------


def model_quorum(spec: dict) -> list[int]:
    """Replay the operations on plain lists and return the value each read with R replies returns."""
    labels = [node["label"] for node in spec["graph"]["nodes"]][:-1]
    size, n, r = len(labels), spec["n"], spec["r"]
    version = [1 if i < n else 0 for i in range(size)]
    value = [spec["initial"] if i < n else 0 for i in range(size)]
    hint = [-1] * size
    down: set[int] = set()
    writes = 0
    reads = []

    def targets() -> dict[int, int]:
        up = [i for i in range(size) if i not in down][:n]
        missing = [i for i in range(n) if i in down]
        return {i: (-1 if i < n else missing.pop(0)) for i in up}

    def put(node: int, owner: int, v: int, x: int) -> None:
        if v > version[node]:
            version[node], value[node] = v, x
        if owner >= 0:
            hint[node] = owner

    for op in spec["ops"]:
        if op["op"] == "down":
            down.add(labels.index(op["node"]))
        elif op["op"] == "up":
            node = labels.index(op["node"])
            down.discard(node)
            for holder in range(size):
                if hint[holder] == node:
                    if version[holder] > version[node]:
                        version[node], value[node] = version[holder], value[holder]
                    hint[holder], version[holder], value[holder] = -1, 0, 0
        else:
            owners = targets()
            replies = [labels.index(name) for name in op["replies"]]
            if op["op"] == "write":
                writes += 1
                for node in replies:
                    put(node, owners[node], writes + 1, op["value"])
            else:
                if len(replies) >= r:
                    first = replies[:r]
                    newest = max(version[node] for node in first)
                    reads.append(next(value[node] for node in first if version[node] == newest))
                if len(replies) >= r:
                    newest = max(version[node] for node in replies)
                    source = value[next(node for node in replies if version[node] == newest)]
                    for node in replies:
                        if version[node] < newest:
                            put(node, owners[node], newest, source)
    return reads


@settings(max_examples=150, deadline=None)
@given(seeds)
def test_quorum_reads_match_a_model(seed):
    spec = quorum_script(Prng(seed))
    t, out = recording()
    quorum_replication.run(spec, t)
    assert var_values(events(out), "read") == model_quorum(spec)


@st.composite
def strict_quorums(draw):
    """No failures, R + W > N, every write acknowledged by at least W replicas and every read answered
    by at least R."""
    size = draw(st.integers(4, 6))
    n = draw(st.integers(1, 3))
    r = draw(st.integers(1, n))
    w = draw(st.integers(n - r + 1, n))
    labels = [chr(ord("A") + k) for k in range(size)]
    ops = []
    for _ in range(draw(st.integers(1, 8))):
        replies = draw(st.permutations(labels[:n]))
        if draw(st.booleans()):
            ops.append({"op": "write", "value": draw(st.integers(0, 99)), "replies": replies[:draw(st.integers(w, n))]})
        else:
            ops.append({"op": "read", "replies": replies[:draw(st.integers(r, n))]})
    nodes = [{"label": label} for label in labels] + [{"label": "client"}]
    edges = [[k, (k + 1) % size] for k in range(size)] + [[size, k] for k in range(size)]
    return {"graph": {"directed": False, "nodes": nodes, "edges": edges}, "n": n, "r": r, "w": w,
            "initial": draw(st.integers(0, 99)), "ops": ops}


@settings(max_examples=150, deadline=None)
@given(strict_quorums())
def test_overlapping_quorums_read_the_latest_write(spec):
    t, out = recording()
    quorum_replication.run(spec, t)
    latest = spec["initial"]
    expected = []
    for op in spec["ops"]:
        if op["op"] == "write":
            latest = op["value"]
        else:
            expected.append(latest)
    assert var_values(events(out), "read") == expected


# -- PBFT ---------------------------------------------------------------------------------


@settings(max_examples=150, deadline=None)
@given(seeds)
def test_pbft_honest_replicas_agree_with_at_most_f_faults(seed):
    spec = pbft_replicas(Prng(seed))
    t, out = recording()
    tells = [None] * len(spec["graph"]["nodes"])
    labels = [node["label"] for node in spec["graph"]["nodes"]]
    for liar in spec["faulty"]:
        tells[labels.index(liar["replica"])] = liar["tells"]
    executed = pbft.pbft(t.graph("replicas", spec["graph"]), t, spec["f"], tells)
    honest = {executed[i] for i in range(len(tells)) if tells[i] is None and executed[i] != "-"}
    if len(spec["faulty"]) <= spec["f"]:
        assert len(honest) <= 1
    if not spec["faulty"]:
        assert executed == ["a"] * len(tells)
    disagreement = any("different requests" in note for note in notes(events(out)))
    assert disagreement == (len(honest) == 2)


# -- MapReduce ----------------------------------------------------------------------------


@settings(max_examples=150, deadline=None)
@given(seeds)
def test_mapreduce_counts_words_and_times_the_job(seed):
    spec = mapreduce_job(Prng(seed))
    t, out = recording()
    output = mapreduce.mapreduce(spec["documents"], spec["reducers"], spec["combiner"], spec["speeds"], spec["backup"], t)
    trace = events(out)
    counts = Counter(word for document in spec["documents"] for word in document.split())
    reducers = spec["reducers"]
    expected = [(word, counts[word]) for r in range(reducers) for word in sorted(counts) if fnv(word) % reducers == r]
    assert output == expected
    load = [0] * reducers
    for document in spec["documents"]:
        words = document.split()
        for word in (dict.fromkeys(words) if spec["combiner"] else words):
            load[fnv(word) % reducers] += 1
    assert var_values(trace, "pairs shuffled")[-1] == sum(load)
    sizes = [len(document.split()) for document in spec["documents"]]
    finish = [sizes[m] * spec["speeds"][m] for m in range(len(sizes))]
    map_end = max(finish)
    if spec["backup"] and len(sizes) > 1:
        last = finish.index(map_end)
        launch = max(finish[m] for m in range(len(sizes)) if m != last)
        idle = min(range(len(sizes)), key=lambda m: (finish[m], m))
        map_end = min(map_end, launch + sizes[last] * spec["speeds"][idle])
    assert var_values(trace, "map phase ends") == [map_end]
    assert var_values(trace, "job ends") == [map_end + max(load)]


# -- contract net -------------------------------------------------------------------------


def model_contract_net(spec: dict) -> tuple[int, int, list[int]]:
    """The greedy award and round robin, written again. Return both makespans and each worker's
    promised finishing time."""
    kinds = spec["kinds"]
    workers = spec["workers"]
    cost = [w["cost"] for w in workers]
    claims = [w.get("claims", w["cost"]) for w in workers]
    tasks = [(kinds.index(task["kind"]), task["size"]) for task in spec["tasks"]]
    held = [0] * len(workers)
    promised = [0] * len(workers)
    actual = [0] * len(workers)
    for kind, size in tasks:
        able = [w for w in range(len(workers)) if cost[w][kind] > 0]
        open_ = [w for w in able if held[w] < spec["capacity"]]
        if open_:
            winner = min(open_, key=lambda w: (promised[w] + size * claims[w][kind], w))
        else:
            winner = min(able, key=lambda w: (promised[w], w))
        held[winner] += 1
        promised[winner] += size * claims[winner][kind]
        actual[winner] += size * cost[winner][kind]
    dealt = [0] * len(workers)
    turn = 0
    for kind, size in tasks:
        while cost[turn % len(workers)][kind] == 0:
            turn += 1
        dealt[turn % len(workers)] += size * cost[turn % len(workers)][kind]
        turn += 1
    return max(actual), max(dealt), promised


@settings(max_examples=150, deadline=None)
@given(seeds)
def test_contract_net_matches_a_model(seed):
    spec = contract_tasks(Prng(seed))
    t, out = recording()
    contract_net.run(spec, t)
    trace = events(out)
    chart = next(event for event in trace if event["op"] == "array.new" and event["id"] == "last task done")
    net, dealt, _ = model_contract_net(spec)
    assert chart["values"][:2] == [net, dealt]
    kinds = spec["kinds"]
    hardest = max(task["size"] * min(w["cost"][kinds.index(task["kind"])] for w in spec["workers"]
                                     if w["cost"][kinds.index(task["kind"])] > 0) for task in spec["tasks"])
    assert min(chart["values"]) >= hardest  # no schedule beats the slowest task on its best worker
    honest = all("claims" not in w or w["claims"] == w["cost"] for w in spec["workers"])
    if honest:
        assert not any("promised to finish" in note for note in notes(trace))


# -- voting rules -------------------------------------------------------------------------


def model_winners(spec: dict) -> list[str]:
    names = spec["candidates"]
    votes = [b["ranking"] for b in spec["ballots"] for _ in range(b["count"])]
    m = len(names)

    def first_listed_best(score: dict) -> str:
        top = max(score.values())
        return next(c for c in names if score[c] == top)

    plurality = first_listed_best({c: sum(1 for v in votes if v[0] == c) for c in names})
    borda = first_listed_best({c: sum(m - 1 - v.index(c) for v in votes) for c in names})
    remaining = list(names)
    while True:
        tally = {c: sum(1 for v in votes if next(x for x in v if x in remaining) == c) for c in remaining}
        leader = next(c for c in remaining if tally[c] == max(tally.values()))
        if 2 * tally[leader] > len(votes) or len(remaining) == 1:
            runoff = leader
            break
        fewest = min(tally.values())
        remaining.remove([c for c in remaining if tally[c] == fewest][-1])
    condorcet = "none"
    for a in names:
        if all(2 * sum(1 for v in votes if v.index(a) < v.index(b)) > len(votes) for b in names if b != a):
            condorcet = a
    return [plurality, borda, runoff, condorcet]


@settings(max_examples=200, deadline=None)
@given(seeds)
def test_voting_rules_match_a_model(seed):
    spec = ballots(Prng(seed))
    t, out = recording()
    voting_rules.run(spec, t)
    trace = events(out)
    got = [var_values(trace, name)[-1] for name in ("plurality winner", "Borda winner", "runoff winner",
                                                     "Condorcet winner")]
    assert got == model_winners(spec)


# -- capability tokens --------------------------------------------------------------------


def model_allowed(spec: dict) -> list[bool]:
    def mac(key: int, message: str) -> int:
        return fnv(f"{key:08x}:{message}")

    def chain(caveats: list[str]) -> int:
        signature = mac(spec["root_key"], spec["id"])
        for caveat in caveats:
            signature = mac(signature, caveat)
        return signature

    def holds(caveat: str, request: dict) -> bool:
        kind, value = caveat.split(" ", 1)
        if kind == "path":
            return request["path"][:len(value)] == value
        if kind == "op":
            return request["op"] == value
        if kind == "expires":
            return request["time"] < int(value)
        return False

    caveats = [c["caveat"] for c in spec["caveats"]]
    signature = chain(caveats)
    result = []
    for request in spec["requests"]:
        shown = [c for k, c in enumerate(caveats) if k != request.get("drop", -1)]
        result.append(chain(shown) == signature and all(holds(c, request) for c in caveats))
    return result


@settings(max_examples=200, deadline=None)
@given(seeds)
def test_capability_tokens_match_a_model(seed):
    spec = token(Prng(seed))
    t, _ = recording()
    caveats = [c["caveat"] for c in spec["caveats"]]
    added_by = [c["by"] for c in spec["caveats"]]
    allowed = capability_tokens.capability(spec["root_key"], spec["id"], caveats, added_by, spec["requests"], t)
    assert allowed == model_allowed(spec)
    for request, ok in zip(spec["requests"], allowed):
        if "drop" in request:
            assert not ok  # a token with a caveat removed never passes


# -- HTN planning -------------------------------------------------------------------------


def simulate(spec: dict, plan: list[tuple]) -> tuple[int, int, bool] | None:
    """Run the actions from the start, checking every precondition; None if one is false."""
    places, distance = spec["places"], spec["distance"]
    stations = [places.index(s) for s in spec["stations"]]
    at, cash, ticket = places.index(spec["start"]), spec["cash"], False
    for action in plan:
        kind = action[0]
        if at != action[1]:
            return None
        if kind == "walk" and distance[action[1]][action[2]] <= spec["walk_limit"]:
            at = action[2]
        elif kind == "taxi" and cash >= spec["taxi_base"] + distance[action[1]][action[2]]:
            cash -= spec["taxi_base"] + distance[action[1]][action[2]]
            at = action[2]
        elif kind == "buy" and at in stations and not ticket and cash >= spec["ticket_price"]:
            cash -= spec["ticket_price"]
            ticket = True
        elif kind == "train" and ticket and action[1] in stations and action[2] in stations:
            at, ticket = action[2], False
        else:
            return None
    return at, cash, ticket


def shortest_plan(spec: dict) -> int:
    """Breadth-first search over (place, cash, ticket), written again. -1 if the goal is unreachable."""
    places, distance = spec["places"], spec["distance"]
    stations = [places.index(s) for s in spec["stations"]]
    goal = places.index(spec["goal"])
    start = (places.index(spec["start"]), spec["cash"], False)
    seen = {start: 0}
    queue = deque([start])
    while queue:
        at, cash, ticket = queue.popleft()
        if at == goal:
            return seen[(at, cash, ticket)]
        moves = []
        for b in range(len(places)):
            if b != at and distance[at][b] <= spec["walk_limit"]:
                moves.append((b, cash, ticket))
            if b != at and cash >= spec["taxi_base"] + distance[at][b]:
                moves.append((b, cash - spec["taxi_base"] - distance[at][b], ticket))
        if at in stations and not ticket and cash >= spec["ticket_price"]:
            moves.append((at, cash - spec["ticket_price"], True))
        if at in stations and ticket:
            moves += [(s, cash, False) for s in stations if s != at]
        for state in moves:
            if state not in seen:
                seen[state] = seen[(at, cash, ticket)] + 1
                queue.append(state)
    return -1


@settings(max_examples=200, deadline=None)
@given(seeds)
def test_htn_plans_are_valid_and_no_shorter_than_optimal(seed):
    spec = town(Prng(seed))
    t, _ = recording()
    places = spec["places"]
    domain = htn_planning.Domain(places, spec["stations"], spec["distance"], spec["walk_limit"], spec["taxi_base"],
                                 spec["ticket_price"])
    plan = htn_planning.htn_plan(domain, places.index(spec["start"]), places.index(spec["goal"]), spec["cash"], t)
    best = shortest_plan(spec)
    start = (places.index(spec["start"]), spec["cash"], False)
    assert htn_planning.flat_search(domain, start, places.index(spec["goal"]))[1] == best
    if plan is not None:
        end = simulate(spec, plan)
        assert end is not None and end[0] == places.index(spec["goal"])
        assert len(plan) >= best >= 0


# -- log template mining ------------------------------------------------------------------


@settings(max_examples=200, deadline=None)
@given(seeds, st.booleans())
def test_every_line_fits_its_template(seed, strict):
    spec = log_lines(Prng(seed))
    if strict:
        spec["threshold"] = 100
    t, _ = recording()
    width = max(len(line.split()) for line in spec["lines"])
    miner = log_template_mining.Miner(spec["depth"], spec["threshold"], width, t)
    joined = [miner.add(line) for line in spec["lines"]]
    assert Counter(joined) == Counter(dict(enumerate(miner.counts)))
    for line, number in zip(spec["lines"], joined):
        tokens, template = line.split(), miner.templates[number]
        assert len(template) == len(tokens)
        assert all(a == "<*>" or a == b for a, b in zip(template, tokens))
        route = ["<*>" if any(ch.isdigit() for ch in tok) else tok for tok in tokens[:spec["depth"]]]
        first = spec["lines"][joined.index(number)].split()
        assert route == ["<*>" if any(ch.isdigit() for ch in tok) else tok for tok in first[:spec["depth"]]]
    if spec["threshold"] == 100:
        assert len(miner.templates) == len(set(spec["lines"]))
