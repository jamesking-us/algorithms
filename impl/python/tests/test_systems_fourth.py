"""Lamport and vector clocks, Raft leader election, two-phase commit, gossip, Go-Back-N, TCP congestion
control and distance-vector routing, each checked against an independent model or against the
invariants that define it."""

import heapq
import io
import json
from collections import deque

from hypothesis import given, settings
from hypothesis import strategies as st

from algoviz import Prng, Tracer
from topics.systems import (
    distance_vector_routing,
    gossip_protocol,
    lamport_clocks,
    raft_leader_election,
    sliding_window_protocol,
    tcp_congestion_control,
    two_phase_commit,
    vector_clocks,
)


def recording() -> tuple[Tracer, io.StringIO]:
    out = io.StringIO()
    return Tracer(out), out


def notes(out: io.StringIO) -> list[str]:
    events = [json.loads(line) for line in out.getvalue().splitlines()]
    return [e["text"] for e in events if e["op"] == "note"]


# -- Lamport and vector clocks ---------------------------------------------------------


@st.composite
def message_runs(draw) -> tuple[int, list[list]]:
    """Processes and events where every receive takes a message sent to that process and not yet
    received, in any order."""
    p = draw(st.integers(2, 4))
    events: list[list] = []
    pending: list[int] = []
    receivers: list[int] = []
    for _ in range(draw(st.integers(2, 20))):
        kind = draw(st.sampled_from(["local", "send", "receive"]))
        if kind == "receive" and pending:
            m = pending.pop(draw(st.integers(0, len(pending) - 1)))
            events.append(["receive", receivers[m], m])
        elif kind == "send":
            q = draw(st.integers(0, p - 1))
            r = draw(st.integers(0, p - 1).filter(lambda r: r != q))
            receivers.append(r)
            pending.append(len(receivers) - 1)
            events.append(["send", q, r])
        else:
            events.append(["local", draw(st.integers(0, p - 1))])
    return p, events


def precedes(p: int, events: list[list]) -> list[list[bool]]:
    """before[a][b]: a happened before b, the transitive closure of process order and message edges."""
    n = len(events)
    before = [[False] * n for _ in range(n)]
    sent_by = []
    last = [-1] * p
    for k, event in enumerate(events):
        if event[0] == "send":
            sent_by.append(k)
        if last[event[1]] >= 0:
            before[last[event[1]]][k] = True
        if event[0] == "receive":
            before[sent_by[event[2]]][k] = True
        last[event[1]] = k
    for m in range(n):  # Warshall
        for a in range(n):
            if before[a][m]:
                for b in range(n):
                    if before[m][b]:
                        before[a][b] = True
    return before


def clock_run(p: int, events: list[list], module, t: Tracer):
    timeline = t.plane("timeline", {"x_min": 0, "x_max": len(events) + 1, "y_min": 0, "y_max": p + 1})
    processes = [chr(ord("A") + q) for q in range(p)]
    if module is lamport_clocks:
        return timeline, lamport_clocks.lamport(processes, events, timeline, t)
    return timeline, vector_clocks.vector_clocks(processes, events, timeline, t)


@given(message_runs())
def test_lamport_clock_condition_and_queries(run):
    p, events = run
    t, _ = recording()
    timeline, clock = clock_run(p, events, lamport_clocks, t)
    before = precedes(p, events)
    n = len(events)
    for a in range(n):
        for b in range(a + 1, n):
            if before[a][b]:
                assert clock[a] < clock[b]  # the clock condition
            assert lamport_clocks.compare(timeline, p, events, clock, a, b, t) == before[a][b]
    # Each clock is one more than the largest clock it has seen: the previous local event or the send.
    sent_by = [k for k, e in enumerate(events) if e[0] == "send"]
    for k, event in enumerate(events):
        seen = [clock[e] for e in range(k) if events[e][1] == event[1]][-1:]
        if event[0] == "receive":
            seen.append(clock[sent_by[event[2]]])
        assert clock[k] == max(seen, default=0) + 1


@given(message_runs())
def test_vector_clocks_characterise_happened_before(run):
    p, events = run
    t, _ = recording()
    timeline, vectors = clock_run(p, events, vector_clocks, t)
    before = precedes(p, events)
    n = len(events)
    for k in range(n):
        for r in range(p):  # entry r counts the events of process r in k's past, k included
            past = sum(1 for e in range(n) if events[e][1] == r and (before[e][k] or e == k))
            assert vectors.value(k, r) == past
    for a in range(n):
        for b in range(n):
            if a != b:
                expected = -1 if before[a][b] else 1 if before[b][a] else 0
                assert vector_clocks.compare(vectors, timeline, p, a, b, t) == expected


# -- Raft leader election ---------------------------------------------------------------


def complete_graph(n: int) -> dict:
    return {"directed": False, "nodes": [{"label": f"S{i + 1}"} for i in range(n)],
            "edges": [[u, v] for u in range(n) for v in range(u + 1, n)]}


@st.composite
def clusters(draw) -> dict:
    n = draw(st.integers(3, 5))
    timeout = draw(st.integers(2, 8))
    ticks = draw(st.integers(1, 60))
    crashes = []
    for server in draw(st.lists(st.integers(0, n - 1), max_size=2, unique=True)):
        down = draw(st.integers(1, ticks))
        crashes.append([server, down, down + draw(st.integers(1, 20))])
    return {"n": n, "seed": draw(st.integers(0, 10**6)), "timeout": timeout, "spread": draw(st.integers(1, 6)),
            "heartbeat": draw(st.integers(1, timeout)), "delay": draw(st.integers(1, 3)), "ticks": ticks,
            "crashes": crashes}


@given(clusters())
@settings(deadline=None)
def test_raft_elects_at_most_one_leader_per_term(c):
    t, out = recording()
    g = t.graph("cluster", complete_graph(c["n"]))
    raft = raft_leader_election.Raft(g, t, Prng(c["seed"]), c["timeout"], c["spread"],
                                     c["heartbeat"], c["delay"])
    leader_of: dict[int, int] = {}
    for _ in range(c["ticks"]):
        raft.tick(c["crashes"])
        for i in range(c["n"]):
            if raft.role[i] == raft_leader_election.LEADER:
                assert leader_of.setdefault(raft.term[i], i) == i  # election safety
                assert 2 * raft.votes[i] > c["n"]
        for i in range(c["n"]):  # nobody votes for a server with a term ahead of its own
            v = raft.voted_for[i]
            assert v == -1 or raft.term[v] >= raft.term[i] or raft.role[v] == raft_leader_election.DOWN
    terms = [int(note.rsplit(" ", 1)[1]) for note in notes(out) if "leader of term" in note]
    assert len(terms) == len(set(terms))


# -- two-phase commit -------------------------------------------------------------------


@given(st.lists(st.sampled_from(["yes", "no", "silent"]), min_size=1, max_size=4),
       st.sampled_from(["none", "before-decision", "after-decision"]), st.integers(1, 5), st.integers(1, 5))
def test_two_phase_commit_commits_only_on_unanimous_yes(votes, crash, timeout, downtime):
    t, out = recording()
    n = len(votes)
    g = t.graph("network", {"directed": False, "nodes": [{"label": "Coord"}] + [{"label": str(p)} for p in range(n)],
                            "edges": [[0, p] for p in range(1, n + 1)]})
    decision = two_phase_commit.two_phase_commit(g, votes, timeout, crash, downtime, t)
    assert decision == ("commit" if all(v == "yes" for v in votes) and crash != "before-decision" else "abort")
    # The coordinator and every yes voter log the decision; a no voter logged its abort when it voted.
    events = [json.loads(line) for line in out.getvalue().splitlines()]
    logs: dict[str, str] = {}
    for e in events:
        if e["op"] == "text.new":
            logs[e["id"]] = e["text"]
        elif e["op"] == "text.append":
            logs[e["id"]] += e["text"]
    assert logs["Coord log"].split() == ["prepare", decision, "end"]
    for p, vote in enumerate(votes):
        log = logs[f"{p} log"].split()
        if vote == "silent":
            assert log == []
        elif vote == "no":
            assert log == ["abort"]  # it aborted alone and needs no decision
        else:
            assert log == ["prepared", decision]


# -- gossip -------------------------------------------------------------------------------


@st.composite
def gossip_runs(draw) -> dict:
    n = draw(st.integers(1, 12))
    pairs = [[u, v] for u in range(n) for v in range(u + 1, n)]
    edges = draw(st.lists(st.sampled_from(pairs), unique_by=tuple, max_size=20)) if pairs else []
    return {"graph": {"directed": False, "nodes": [{"label": str(i)} for i in range(n)], "edges": edges},
            "seed": draw(st.integers(0, 10**6)), "source": draw(st.integers(0, n - 1)),
            "mode": draw(st.sampled_from(["push", "pull", "push-pull"])), "fanout": draw(st.integers(1, 3)),
            "stop": draw(st.integers(0, 3)), "max_rounds": draw(st.integers(1, 30))}


@given(gossip_runs())
def test_gossip_spreads_one_hop_per_round_along_edges(r):
    t, _ = recording()
    g = t.graph("network", r["graph"])
    heard = gossip_protocol.gossip(g, t, r["seed"], r["source"], r["mode"], r["fanout"], r["stop"], r["max_rounds"])
    n = len(r["graph"]["nodes"])
    neighbours = [[] for _ in range(n)]
    for u, v in r["graph"]["edges"]:
        neighbours[u].append(v)
        neighbours[v].append(u)
    hops = [-1] * n  # breadth-first distances from the source
    hops[r["source"]] = 0
    queue = deque([r["source"]])
    while queue:
        u = queue.popleft()
        for v in neighbours[u]:
            if hops[v] == -1:
                hops[v] = hops[u] + 1
                queue.append(v)
    assert heard[r["source"]] == 0
    for v in range(n):
        if hops[v] == -1:
            assert heard[v] == -1  # unreachable nodes never hear
        if heard[v] > 0:
            assert heard[v] >= hops[v]
            assert heard[v] <= r["max_rounds"]
            assert any(0 <= heard[u] < heard[v] for u in neighbours[v])  # told by a node that knew already


@given(st.integers(0, 10**6), st.integers(2, 12))
def test_push_gossip_on_a_complete_graph_informs_everyone(seed, n):
    t, _ = recording()
    g = t.graph("network", complete_graph(n))
    heard = gossip_protocol.gossip(g, t, seed, 0, "push-pull", 1, 0, 200)
    assert min(heard) >= 0


# -- Go-Back-N --------------------------------------------------------------------------


@st.composite
def links(draw) -> dict:
    data = draw(st.text(alphabet="ABCDEFGHIJ", min_size=1, max_size=10))
    n = len(data)
    return {"data": data, "window": draw(st.integers(1, 6)), "delay": draw(st.integers(1, 3)),
            "timeout": draw(st.integers(1, 12)),
            "lost_frames": draw(st.lists(st.tuples(st.integers(0, n - 1), st.integers(1, 3)).map(list), max_size=5)),
            "lost_acks": draw(st.lists(st.integers(0, n - 1), max_size=4))}


@given(links())
def test_go_back_n_delivers_everything_in_order(link):
    t, _ = recording()
    delivered, transmissions = sliding_window_protocol.go_back_n(
        link["data"], link["window"], link["delay"], link["timeout"], link["lost_frames"], link["lost_acks"], t)
    assert delivered == link["data"]
    assert transmissions >= len(link["data"])
    if not link["lost_frames"] and not link["lost_acks"] and link["timeout"] >= 2 * link["delay"]:
        assert transmissions == len(link["data"])  # nothing lost and no premature timeout: no resends


# -- TCP congestion control ---------------------------------------------------------------


def reference_windows(rtts: int, ssthresh: int, capacity: int, timeouts: list[int], variant: str) -> list[int]:
    """The congestion window as a state machine with an explicit phase."""
    phase = "slow start"
    cwnd = 1
    windows = []
    for r in range(1, rtts + 1):
        windows.append(cwnd)
        if r in timeouts or cwnd > capacity:
            ssthresh = max(2, cwnd // 2)
            if r not in timeouts and variant == "reno":
                phase, cwnd = "avoidance", ssthresh
            else:
                phase, cwnd = "slow start", 1
        elif phase == "slow start" and cwnd < ssthresh:
            cwnd = min(ssthresh, cwnd * 2)
        else:
            phase, cwnd = "avoidance", cwnd + 1
    return windows


@given(st.integers(1, 40), st.integers(2, 64), st.integers(1, 50), st.lists(st.integers(1, 40), max_size=3),
       st.sampled_from(["reno", "tahoe"]))
def test_congestion_window_matches_model(rtts, ssthresh, capacity, timeouts, variant):
    t, _ = recording()
    used = tcp_congestion_control.congestion_control(rtts, ssthresh, capacity, timeouts, variant, t)
    assert used == reference_windows(rtts, ssthresh, capacity, timeouts, variant)
    first_loss = next((r for r in range(rtts) if r + 1 in timeouts or used[r] > capacity), rtts)
    assert all(w <= max(capacity + 1, 2) for w in used[first_loss + 1:])  # after a loss it stays near capacity


# -- distance-vector routing ------------------------------------------------------------


@st.composite
def networks(draw) -> dict:
    n = draw(st.integers(1, 6))
    pairs = [(u, v) for u in range(n) for v in range(u + 1, n)]
    chosen = draw(st.lists(st.sampled_from(pairs), unique=True, max_size=10)) if pairs else []
    edges = [[u, v, draw(st.integers(1, 9))] for u, v in chosen]
    infinity = draw(st.integers(10, 20))
    changes = []
    round_ = 0
    for _ in range(draw(st.integers(0, 3)) if edges else 0):
        round_ += draw(st.integers(0, 5))
        u, v, _ = draw(st.sampled_from(edges))
        changes.append([round_, u, v, draw(st.sampled_from([infinity] + list(range(1, 10))))])
    return {"graph": {"directed": False, "nodes": [{"label": str(i)} for i in range(n)], "edges": edges},
            "infinity": infinity, "changes": changes, "poisoned_reverse": draw(st.booleans()),
            "watch": draw(st.integers(0, n - 1))}


def capped_distances(n: int, edges: dict, infinity: int) -> list[list[int]]:
    """Dijkstra from every router over the links that are up, with unreachable shown as infinity."""
    result = []
    for s in range(n):
        dist = [infinity] * n
        dist[s] = 0
        heap = [(0, s)]
        while heap:
            d, u = heapq.heappop(heap)
            if d > dist[u]:
                continue
            for (a, b), cost in edges.items():
                if cost < infinity and u in (a, b):
                    v = b if u == a else a
                    if d + cost < dist[v]:
                        dist[v] = d + cost
                        heapq.heappush(heap, (d + cost, v))
        result.append([min(d, infinity) for d in dist])
    return result


@given(networks())
@settings(deadline=None)
def test_distance_vector_converges_to_shortest_paths(net):
    t, out = recording()
    g = t.graph("network", net["graph"])
    dist = distance_vector_routing.distance_vector(g, t, net["infinity"], net["watch"], net["changes"],
                                                   net["poisoned_reverse"], 1000)
    assert "the tables have converged" in notes(out)[-1]
    edges = {(u, v): cost for u, v, cost in net["graph"]["edges"]}
    for _, u, v, cost in net["changes"]:
        edges[(u, v)] = cost
    assert dist == capped_distances(len(net["graph"]["nodes"]), edges, net["infinity"])
