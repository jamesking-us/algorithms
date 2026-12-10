"""Write-ahead logging, MVCC, bully election, Chandy-Lamport snapshots and Paxos, each checked against an
independent model or against the invariants that define it."""

import io
import json
from collections import deque

from hypothesis import given, settings
from hypothesis import strategies as st

from algoviz import Prng, Tracer
from fuzzing.p6_distributed import bully_run, mvcc_schedule, paxos_run, token_passing, wal_operations
from topics.systems import bully_election, chandy_lamport_snapshot, mvcc, paxos, write_ahead_log


def recording() -> tuple[Tracer, io.StringIO]:
    out = io.StringIO()
    return Tracer(out), out


def events(out: io.StringIO) -> list[dict]:
    return [json.loads(line) for line in out.getvalue().splitlines()]


seeds = st.integers(0, 2**32 - 1)


# -- write-ahead logging -----------------------------------------------------------------


@given(seeds)
@settings(deadline=None)
def test_recovery_keeps_exactly_the_committed_changes(seed):
    w = wal_operations(Prng(seed))
    t, out = recording()
    db = write_ahead_log.wal(t, w["values"], w["transactions"], w["log_size"], w["ops"])
    # Model: apply, in order, the updates of the transactions that committed before the crash.
    committed = {op[1] for op in w["ops"] if op[0] == "commit"}
    expected = list(w["values"])
    for op in w["ops"]:
        if op[0] == "update" and op[1] in committed:
            expected[op[2] - 1] = op[3]
    assert [db.buffer.value(p, write_ahead_log.VALUE) for p in range(len(expected))] == expected
    # The write-ahead rule: a page reaches disk only after the log record of its latest change.
    flushed = 0
    for e in events(out):
        if e["op"] == "var" and e["name"] == "flushed to LSN":
            flushed = e["value"]
        elif e["op"] == "grid.set" and e["id"] == "disk" and e["c"] == write_ahead_log.PAGE_LSN:
            assert e["value"] <= flushed


def test_redo_skips_changes_already_on_disk():
    t, out = recording()
    ops = [["update", 1, 1, 7], ["commit", 1], ["write", 1], ["update", 2, 2, 9], ["write", 2]]
    db = write_ahead_log.wal(t, [1, 2], 2, 6, ops)
    texts = [e["text"] for e in events(out) if e["op"] == "note"]
    assert sum("redo skips" in text for text in texts) == 2
    assert [db.buffer.value(p, 0) for p in range(2)] == [7, 2]


# -- MVCC ---------------------------------------------------------------------------------


def snapshot_model(initial: list[int], schedule: list[list]) -> tuple[list[int], dict[int, bool]]:
    """Snapshot isolation by brute force: every key keeps its whole committed history."""
    history = {k + 1: [(0, v)] for k, v in enumerate(initial)}  # key -> [(commit time, value)]
    clock = 0
    snapshot: dict[int, int] = {}
    pending: dict[int, dict[int, int]] = {}
    outcome: dict[int, bool] = {}
    reads = []
    for step in schedule:
        if step[0] == "begin":
            snapshot[step[1]] = clock
            pending[step[1]] = {}
        elif step[0] == "read":
            txn, key = step[1], step[2]
            if key in pending[txn]:
                reads.append(pending[txn][key])
            else:
                reads.append([v for time, v in history[key] if time <= snapshot[txn]][-1])
        elif step[0] == "write":
            pending[step[1]][step[2]] = step[3]
        elif step[0] == "commit":
            txn = step[1]
            if any(history[key][-1][0] > snapshot[txn] for key in pending[txn]):
                outcome[txn] = False
                continue
            if pending[txn]:
                clock += 1
                for key in sorted(pending[txn]):
                    history[key].append((clock, pending[txn][key]))
            outcome[txn] = True
    return reads, outcome


@given(seeds)
@settings(deadline=None)
def test_mvcc_matches_snapshot_isolation(seed):
    m = mvcc_schedule(Prng(seed))
    db, reads = mvcc.mvcc(Tracer.none(), m["initial"], m["slots"], m["transactions"], m["schedule"])
    expected_reads, outcome = snapshot_model(m["initial"], m["schedule"])
    assert reads == expected_reads
    for txn, committed in outcome.items():
        assert db.status[txn - 1] == (mvcc.COMMITTED if committed else mvcc.ABORTED)


def test_vacuum_frees_versions_no_snapshot_can_see():
    schedule = [["begin", 1], ["begin", 2], ["write", 2, 1, 5], ["commit", 2], ["begin", 3], ["write", 3, 1, 6],
                ["commit", 3], ["vacuum"]]
    db, _ = mvcc.mvcc(Tracer.none(), [4], 3, 3, schedule)
    # T1 still reads the first version; the middle one, valid [1, 2), is invisible to everyone.
    assert db.used == [True, False, True]


# -- bully election ------------------------------------------------------------------------


@st.composite
def bully_runs(draw) -> dict:
    """Crashes and restarts in the first 20 ticks, then, to be sure someone notices, a detection by the
    lowest process alive at the end."""
    n = draw(st.integers(2, 7))
    delay = draw(st.integers(1, 3))
    crashes = []
    for process in draw(st.lists(st.integers(0, n - 1), max_size=n - 1, unique=True)):
        down = draw(st.integers(1, 15))
        up = draw(st.one_of(st.just(-1), st.integers(down + 1, 20)))
        crashes.append([process, down, up])
    alive = [p for p in range(n) if all(c[0] != p or c[2] != -1 for c in crashes)]
    detections = draw(st.lists(st.tuples(st.integers(0, n - 1), st.integers(2, 20)).map(list), max_size=3))
    detections.append([alive[0], 30])
    return {"n": n, "seed": draw(st.integers(0, 10**6)), "delay": delay,
            "timeout": 2 * delay + draw(st.integers(0, 3)), "crashes": crashes, "detections": detections}


@given(bully_runs())
@settings(deadline=None)
def test_bully_elects_the_highest_live_process(r):
    n = r["n"]
    t = Tracer.none()
    g = t.graph("processes", {"directed": False, "nodes": [{"label": f"P{p + 1}"} for p in range(n)],
                              "edges": [[u, v] for u in range(n) for v in range(u + 1, n)]})
    bully = bully_election.elect(g, t, r["seed"], r["delay"], r["timeout"], 120, r["crashes"], r["detections"])
    alive = [p for p in range(n) if bully.state[p] != bully_election.DOWN]
    highest = max(alive)
    assert bully.state[highest] == bully_election.COORDINATOR
    for p in alive:
        assert bully.coordinator[p] == highest
        assert bully.state[p] in (bully_election.IDLE, bully_election.COORDINATOR)
    assert not bully.in_flight


@given(seeds)
@settings(deadline=None)
def test_bully_fuzz_inputs_run(seed):
    r = bully_run(Prng(seed))
    t = Tracer.none()
    g = t.graph("processes", r["graph"])
    bully = bully_election.elect(g, t, r["seed"], r["delay"], r["timeout"], r["ticks"], r["crashes"], r["detections"])
    coordinators = [p for p in range(g.size()) if bully.state[p] == bully_election.COORDINATOR]
    # Once the run is quiet, no two live processes think they are both coordinator.
    if not bully.in_flight and all(d == -1 for d in bully.deadline):
        assert len(coordinators) <= 1


# -- Chandy-Lamport snapshot ---------------------------------------------------------------


def reference_snapshot(n: int, edges: list[list[int]], tokens: list[int], script: list[list]) -> tuple[list, list]:
    """The algorithm again, written plainly with deques: the recorded state of each process and channel."""
    channels = {(u, v): deque() for u, v in edges}
    balance = list(tokens)
    state: list = [None] * n
    channel_state: dict = {}
    open_channels: set = set()

    def record(p, via):
        state[p] = balance[p]
        for u, v in edges:
            if u == p:
                channels[(u, v)].append("marker")
            if v == p and (u, v) != via:
                open_channels.add((u, v))
                channel_state[(u, v)] = 0

    def receive(c):
        m = channels[c].popleft()
        if m == "marker":
            if state[c[1]] is None:
                channel_state[c] = 0
                record(c[1], c)
            else:
                open_channels.discard(c)
            return
        balance[c[1]] += m
        if c in open_channels:
            channel_state[c] += m

    for e in script:
        if e[0] == "send":
            balance[e[1]] -= e[3]
            channels[(e[1], e[2])].append(e[3])
        elif e[0] == "receive":
            receive((e[1], e[2]))
        elif state[e[1]] is None:
            record(e[1], None)
    while any(channels.values()):
        for u, v in edges:
            if channels[(u, v)]:
                receive((u, v))
    return state, [channel_state.get((u, v)) for u, v in edges]


@given(seeds)
@settings(deadline=None)
def test_snapshot_is_consistent_and_conserves_tokens(seed):
    r = token_passing(Prng(seed))
    t = Tracer.none()
    g = t.graph("processes", r["graph"])
    s = chandy_lamport_snapshot.chandy_lamport(g, t, r["tokens"], r["events"])
    n = g.size()
    edges = r["graph"]["edges"]
    recorded = [s.snapshot.value(row, 0) for row in range(s.snapshot.rows())]
    state, channel_state = reference_snapshot(n, edges, r["tokens"], r["events"])
    if any(e[0] == "snapshot" for e in r["events"]):
        assert recorded[:n] == state
        assert recorded[n:] == channel_state
        assert sum(recorded) == sum(r["tokens"])
    assert all(m >= 0 for m in s.tokens)


# -- Paxos ----------------------------------------------------------------------------------


@given(seeds)
@settings(deadline=None)
def test_paxos_chooses_at_most_one_value(seed):
    r = paxos_run(Prng(seed))
    t, out = recording()
    g = t.graph("cluster", r["graph"])
    px = paxos.paxos(g, t, r["values"], r["starts"], r["delays"], r["retry"], r["down"], r["ticks"])
    acceptors = len(r["graph"]["nodes"]) - 2
    # Replay every acceptance from the trace; a proposal accepted by a majority is chosen.
    accepted_number = [0] * acceptors
    accepted_by: dict[int, set] = {}
    value_of: dict[int, int] = {}
    for e in events(out):
        if e["op"] == "grid.set" and e["id"] == "acceptors" and e["c"] == paxos.ACCEPTED_NUMBER:
            accepted_number[e["r"]] = e["value"]
            accepted_by.setdefault(e["value"], set()).add(e["r"])
        elif e["op"] == "grid.set" and e["id"] == "acceptors" and e["c"] == paxos.ACCEPTED_VALUE:
            number = accepted_number[e["r"]]
            assert value_of.setdefault(number, e["value"]) == e["value"]  # one value per proposal number
    chosen = {value_of[n] for n, who in accepted_by.items() if len(who) >= px.majority}
    assert len(chosen) <= 1
    learned = {px.ptable.value(p, paxos.VALUE) for p in range(2) if px.phase[p] == paxos.LEARNED}
    assert learned <= chosen
    assert chosen <= set(r["values"])


@given(st.lists(st.integers(1, 4), min_size=3, max_size=3), st.integers(1, 90))
def test_a_lone_proposer_gets_its_value_chosen(delays, value):
    t = Tracer.none()
    g = t.graph("cluster", {"directed": False, "nodes": [{"label": x} for x in ["P1", "P2", "A1", "A2", "A3"]],
                            "edges": [[p, a] for p in range(2) for a in range(2, 5)]})
    px = paxos.paxos(g, t, [value, 99], [1, -1], [delays, [1, 1, 1]], [3, 3], [], 20)
    assert px.phase[0] == paxos.LEARNED
    assert px.chosen == value
