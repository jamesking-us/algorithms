"""The adaptive replacement cache, the banker's algorithm, deadlock detection, the bakery algorithm,
the buddy allocator, disk scheduling and the token bucket, each checked against an independent
model or against the invariants that define it."""

import io
import itertools
import json

from hypothesis import example, given, settings
from hypothesis import strategies as st

from algoviz import Tracer
from topics.systems import (
    arc_cache,
    bakery_algorithm,
    bankers_algorithm,
    deadlock_detection,
    elevator_disk_scheduling,
    token_bucket,
)
from topics.systems.buddy_allocator import BuddyAllocator


def events(run, *args) -> list[dict]:
    """Run a topic with a recording tracer and return its events."""
    out = io.StringIO()
    run(*args, Tracer(out))
    return [json.loads(line) for line in out.getvalue().splitlines()]


# -- adaptive replacement cache --------------------------------------------------------


def reference_arc(references: list[int], c: int) -> tuple[list[str], list[list[int]], int]:
    """ARC as Megiddo and Modha's paper states it, on plain lists (least recent first). Return the
    outcome of each reference, the final T1, T2, B1, B2 and p."""
    t1: list[int] = []
    t2: list[int] = []
    b1: list[int] = []
    b2: list[int] = []
    p = 0
    outcomes = []

    def replace(x: int) -> None:
        if t1 and ((x in b2 and len(t1) == p) or len(t1) > p):
            b1.append(t1.pop(0))
        else:
            b2.append(t2.pop(0))

    for x in references:
        if x in t1 or x in t2:  # case I
            (t1 if x in t1 else t2).remove(x)
            t2.append(x)
            outcomes.append("hit")
        elif x in b1:  # case II
            p = min(c, p + max(len(b2) // len(b1), 1))
            replace(x)
            b1.remove(x)
            t2.append(x)
            outcomes.append("ghost")
        elif x in b2:  # case III
            p = max(0, p - max(len(b1) // len(b2), 1))
            replace(x)
            b2.remove(x)
            t2.append(x)
            outcomes.append("ghost")
        else:  # case IV
            if len(t1) + len(b1) == c:
                if len(t1) < c:
                    b1.pop(0)
                    replace(x)
                else:
                    t1.pop(0)
            elif len(t1) + len(b1) < c and len(t1) + len(t2) + len(b1) + len(b2) >= c:
                if len(t1) + len(t2) + len(b1) + len(b2) == 2 * c:
                    b2.pop(0)
                replace(x)
            t1.append(x)
            outcomes.append("miss")
    return outcomes, [t1, t2, b1, b2], p


def reference_lru_hits(references: list[int], c: int) -> int:
    recent: list[int] = []
    hits = 0
    for x in references:
        if x in recent:
            hits += 1
            recent.remove(x)
        elif len(recent) == c:
            recent.pop(0)
        recent.append(x)
    return hits


arc_strategy = st.tuples(st.integers(1, 5), st.lists(st.integers(0, 9), max_size=40))


@given(arc_strategy)
@example((4, [1, 2, 3, 1, 2, 3, 1, 2, 5, 6, 7, 8, 9, 1, 2, 3, 1, 2]))
def test_arc_matches_the_paper(case):
    capacity, references = case
    cache = arc_cache.Arc(Tracer.none(), capacity)
    outcomes = []
    for page in references:
        outcome = cache.request(page)
        outcomes.append(["hit", "ghost", "miss"][outcome])
        # The invariants of ARC: the cache holds at most c pages, T1 and B1 together at most c,
        # all four lists at most 2c, and p stays in 0..c.
        assert cache.t1.size() + cache.t2.size() <= capacity
        assert cache.t1.size() + cache.b1.size() <= capacity
        assert cache.t1.size() + cache.t2.size() + cache.b1.size() + cache.b2.size() <= 2 * capacity
        assert 0 <= cache.p <= capacity
    expected, lists, p = reference_arc(references, capacity)
    assert outcomes == expected
    assert [[node.peek() for node in pages.items] for pages in (cache.t1, cache.t2, cache.b1, cache.b2)] == lists
    assert cache.p == p


@given(arc_strategy)
def test_arc_trace_counts_hits_of_both_caches(case):
    capacity, references = case
    hits = arc_cache.compare(references, capacity, Tracer.none())
    assert hits[0] == reference_arc(references, capacity)[0].count("hit")
    assert hits[1] == reference_lru_hits(references, capacity)


def test_arc_resists_a_scan_that_flushes_lru():
    hits = arc_cache.compare([1, 2, 3, 1, 2, 3, 1, 2, 5, 6, 7, 8, 9, 1, 2, 3, 1, 2], 4, Tracer.none())
    assert hits == [10, 7]


# -- banker's algorithm ----------------------------------------------------------------


def brute_force_safe(available: list[int], allocation: list[list[int]], need: list[list[int]]) -> bool:
    """Is there any order of the processes in which each one's need fits, in turn?"""
    n, m = len(allocation), len(available)
    for order in itertools.permutations(range(n)):
        work = list(available)
        for i in order:
            if any(need[i][r] > work[r] for r in range(m)):
                break
            work = [work[r] + allocation[i][r] for r in range(m)]
        else:
            return True
    return False


@st.composite
def banker_states(draw):
    n = draw(st.integers(1, 5))
    m = draw(st.integers(1, 3))
    maximum = [[draw(st.integers(0, 6)) for _ in range(m)] for _ in range(n)]
    allocation = [[draw(st.integers(0, most)) for most in row] for row in maximum]
    available = [draw(st.integers(0, 4)) for _ in range(m)]
    requests = []
    for _ in range(draw(st.integers(1, 3))):
        i = draw(st.integers(0, n - 1))
        requests.append([i, [draw(st.integers(0, maximum[i][r] - allocation[i][r] + 1)) for r in range(m)]])
    processes = [f"P{i}" for i in range(n)]
    resources = [chr(ord("A") + r) for r in range(m)]
    return {
        "available": available,
        "allocation": {"values": allocation, "row_labels": processes, "col_labels": resources},
        "max": {"values": maximum, "row_labels": processes, "col_labels": resources},
        "requests": requests,
    }


def banker_for(state: dict) -> bankers_algorithm.Banker:
    t = Tracer.none()
    allocation = t.grid("allocation", state["allocation"])
    maximum = t.grid("max", state["max"])
    return bankers_algorithm.Banker(t, allocation, maximum, state["available"],
                                    state["allocation"]["row_labels"], state["allocation"]["col_labels"])


@given(banker_states())
def test_bankers_safety_check_matches_trying_every_order(state):
    banker = banker_for(state)
    available = list(state["available"])
    allocation = [list(row) for row in state["allocation"]["values"]]
    need = [[most - held for most, held in zip(maxes, holds)] for maxes, holds in zip(state["max"]["values"], allocation)]
    safe = banker.is_safe()
    assert safe == brute_force_safe(available, allocation, need)
    if safe:
        # The sequence found is itself a safe order: each need fits in what the ones before released.
        order = [banker.sequence.pop() for _ in range(banker.sequence.size())]
        assert sorted(order) == list(range(len(allocation)))
        work = list(available)
        for i in order:
            assert all(need[i][r] <= work[r] for r in range(len(work)))
            work = [work[r] + allocation[i][r] for r in range(len(work))]


TEXTBOOK = {
    "available": [3, 3, 2],
    "allocation": {"values": [[0, 1, 0], [2, 0, 0], [3, 0, 2], [2, 1, 1], [0, 0, 2]],
                   "row_labels": ["P0", "P1", "P2", "P3", "P4"], "col_labels": ["A", "B", "C"]},
    "max": {"values": [[7, 5, 3], [3, 2, 2], [9, 0, 2], [2, 2, 2], [4, 3, 3]],
            "row_labels": ["P0", "P1", "P2", "P3", "P4"], "col_labels": ["A", "B", "C"]},
    "requests": [[1, [1, 0, 2]], [4, [3, 3, 0]], [0, [0, 2, 0]]],
}


@given(banker_states())
@example(TEXTBOOK)
def test_bankers_requests_match_a_direct_model(state):
    banker = banker_for(state)
    banker.is_safe()
    m = len(state["available"])
    available = list(state["available"])
    allocation = [list(row) for row in state["allocation"]["values"]]
    need = [[most - held for most, held in zip(maxes, holds)] for maxes, holds in zip(state["max"]["values"], allocation)]
    for i, amounts in state["requests"]:
        if any(amounts[r] > need[i][r] for r in range(m)) or any(amounts[r] > available[r] for r in range(m)):
            expected = False
        else:
            after = [available[r] - amounts[r] for r in range(m)]
            allocation[i] = [allocation[i][r] + amounts[r] for r in range(m)]
            need[i] = [need[i][r] - amounts[r] for r in range(m)]
            expected = brute_force_safe(after, allocation, need)
            if expected:
                available = after
            else:
                allocation[i] = [allocation[i][r] - amounts[r] for r in range(m)]
                need[i] = [need[i][r] + amounts[r] for r in range(m)]
        assert banker.request(i, amounts) == expected
        assert [banker.available.value(0, r) for r in range(m)] == available
        assert [[banker.allocation.value(i, r) for r in range(m)] for i in range(len(allocation))] == allocation


def test_bankers_textbook_outcomes():
    trace = events(bankers_algorithm.run, TEXTBOOK)
    first_sequence = []
    for event in trace:
        if event["op"] == "seq.push_back":
            first_sequence.append(event["value"])
        if event["op"] == "note":
            break
    assert first_sequence == [1, 3, 4, 0, 2]
    final = {}
    for event in trace:
        if event["op"] == "grid.mark" and event["id"] == "requests":
            final[event["r"]] = event["state"]
    assert final == {0: "target", 1: "rejected", 2: "rejected"}


# -- deadlock detection ----------------------------------------------------------------


@st.composite
def resource_graphs(draw):
    p = draw(st.integers(1, 6))
    r = draw(st.integers(1, 6))
    holder = [draw(st.integers(-1, p - 1)) for _ in range(r)]
    edges = [[p + k, holder[k]] for k in range(r) if holder[k] >= 0]
    for process in range(p):
        for k in draw(st.lists(st.integers(0, r - 1), max_size=3, unique=True)):
            if holder[k] != process:
                edges.append([process, p + k])
    nodes = [{"label": f"P{k + 1}"} for k in range(p)] + [{"label": f"R{k + 1}"} for k in range(r)]
    return {"processes": p, "graph": {"directed": True, "nodes": nodes, "edges": edges}}


def reference_waits(graph: dict, p: int) -> set[tuple[int, int]]:
    holder = {u: v for u, v in graph["edges"] if u >= p}
    return {(u, holder[v]) for u, v in graph["edges"] if u < p and v in holder}


def reference_deadlocked(waits: set[tuple[int, int]], p: int) -> bool:
    """Peel off processes that wait for nobody still left; a deadlock is whatever cannot be peeled."""
    left = set(range(p))
    changed = True
    while changed:
        changed = False
        for u in sorted(left):
            if not any(a == u and b in left for a, b in waits):
                left.remove(u)
                changed = True
    return bool(left)


@given(resource_graphs())
def test_deadlock_detection_finds_a_cycle_exactly_when_there_is_one(case):
    p = case["processes"]
    cycle = deadlock_detection.detect(case["graph"], p, Tracer.none())
    waits = reference_waits(case["graph"], p)
    assert bool(cycle) == reference_deadlocked(waits, p)
    for k, u in enumerate(cycle):  # every step of the cycle is a real wait
        assert (u, cycle[(k + 1) % len(cycle)]) in waits
    assert len(set(cycle)) == len(cycle)


def test_deadlock_marks_the_resources_on_the_cycle():
    graph = {
        "directed": True,
        "nodes": [{"label": "P1"}, {"label": "P2"}, {"label": "R1"}, {"label": "R2"}],
        "edges": [[0, 2], [2, 1], [1, 3], [3, 0]],
    }
    trace = events(deadlock_detection.detect, graph, 2)
    marked = {e["node"] for e in trace if e["op"] == "graph.node" and e["id"] == "resources" and e["state"] == "path"}
    assert marked == {0, 1, 2, 3}


# -- bakery algorithm ------------------------------------------------------------------


def inside_counts(trace: list[dict]) -> list[int]:
    """How many rows of the shared table are marked as in the critical section, after each event."""
    state: dict[int, str] = {}
    counts = []
    for event in trace:
        if event["op"] == "grid.mark" and event["id"] == "shared" and event["c"] == 0:
            state[event["r"]] = event["state"]
            counts.append(sum(1 for s in state.values() if s == "path"))
    return counts


@settings(max_examples=60)
@given(st.integers(2, 4), st.integers(1, 3), st.integers(0, 10**6))
def test_bakery_keeps_mutual_exclusion(n, rounds, seed):
    trace = events(bakery_algorithm.simulate, n, rounds, seed, True)
    assert max(inside_counts(trace), default=0) <= 1
    most = [e["value"] for e in trace if e["op"] == "var" and e["name"] == "most inside at once"]
    assert most == [1] or most == [0]


@settings(max_examples=40)
@given(st.integers(2, 4), st.integers(1, 2), st.integers(0, 10**6))
def test_bakery_number_is_one_more_than_the_largest_seen(n, rounds, seed):
    """Between raising its choosing flag and writing its number, a thread reads the other numbers;
    the number it takes is one more than the largest of them."""
    trace = events(bakery_algorithm.simulate, n, rounds, seed, True)
    running = -1
    largest: dict[int, int] = {}  # threads in the doorway -> the largest number read so far
    numbers = [0] * n
    taken = 0
    for event in trace:
        if event["op"] == "var" and event["name"] == "running":
            running = int(event["value"][1:])
        elif event["op"] == "grid.set" and event["id"] == "shared" and event["c"] == 0 and event["value"] == 1:
            largest[event["r"]] = 0
        elif event["op"] == "grid.get" and event["id"] == "shared" and event["c"] == 1 and running in largest:
            largest[running] = max(largest[running], numbers[event["r"]])
        elif event["op"] == "grid.set" and event["id"] == "shared" and event["c"] == 1:
            if event["value"] > 0:
                assert event["r"] == running
                assert event["value"] == largest.pop(running) + 1
                taken += 1
            numbers[event["r"]] = event["value"]
    assert taken <= n * rounds


def test_bakery_without_the_choosing_flag_can_break_mutual_exclusion():
    assert bakery_algorithm.simulate(2, 2, 153, False, Tracer.none()) == 2
    assert bakery_algorithm.simulate(2, 2, 153, True, Tracer.none()) == 1


def test_bakery_finishes_every_round():
    trace = events(bakery_algorithm.simulate, 3, 2, 68, True)
    exits = [e for e in trace if e["op"] == "grid.set" and e["id"] == "shared" and e["c"] == 1 and e["value"] == 0]
    assert len(exits) == 3 + 3 * 2  # the initial zeros, then one exit per entry


# -- buddy allocator -------------------------------------------------------------------


@st.composite
def buddy_cases(draw):
    size = 1 << draw(st.integers(1, 6))
    live: list[str] = []
    requests = []
    for k in range(draw(st.integers(0, 20))):
        if live and draw(st.booleans()):
            requests.append(["free", live.pop(draw(st.integers(0, len(live) - 1)))])
        else:
            live.append(f"R{k}")
            requests.append(["malloc", f"R{k}", draw(st.integers(1, size + 2))])
    return size, requests


def free_blocks(allocator: BuddyAllocator) -> list[tuple[int, int]]:
    """(address, size) of every block on the free lists."""
    blocks = []
    for order in range(allocator.top + 1):
        for i in range(allocator.free_lists.size(order)):
            blocks.append((allocator.free_lists.peek_key(order, i), 1 << order))
    return blocks


@given(buddy_cases())
@example((16, [["malloc", "A", 4], ["malloc", "B", 4], ["malloc", "C", 4], ["malloc", "D", 4],
               ["free", "B"], ["free", "C"], ["malloc", "E", 8], ["free", "A"], ["malloc", "F", 8]]))
def test_buddy_allocator_keeps_its_invariants(case):
    size, requests = case
    allocator = BuddyAllocator(Tracer.none(), size)
    for request in requests:
        if request[0] == "malloc":
            units = request[2]
            fitting = [block for block in free_blocks(allocator) if block[1] >= units]
            address = allocator.malloc(request[1], units)
            # A request fails exactly when no free block is big enough.
            assert (address < 0) == (not fitting)
            if address >= 0:
                address, order, _ = allocator.allocated[request[1]]
                assert (1 << order) >= units and (order == 0 or (1 << (order - 1)) < units)
                assert address % (1 << order) == 0
        else:
            allocator.free(request[1])
        blocks = free_blocks(allocator) + [(a, 1 << o) for a, o, _ in allocator.allocated.values()]
        # Free and allocated blocks tile the heap exactly, each aligned to its own size.
        covered = sorted(blocks)
        position = 0
        for address, length in covered:
            assert address == position and address % length == 0
            position += length
        assert position == size
        # No free block has its buddy free too: merging went as far as it could.
        free = set(free_blocks(allocator))
        for address, length in free:
            assert (address ^ length, length) not in free or length == size
    for name in list(allocator.allocated):
        allocator.free(name)
    assert free_blocks(allocator) == [(0, size)]


def test_buddy_rounds_up_and_counts_the_waste():
    allocator = BuddyAllocator(Tracer.none(), 64)
    for name, units in [("A", 9), ("B", 17), ("C", 5), ("D", 3), ("E", 3)]:
        assert allocator.malloc(name, units) >= 0
    assert allocator.wasted == 64 - 37
    assert allocator.malloc("F", 1) == -1


# -- disk scheduling -------------------------------------------------------------------


def reference_seeks(requests: list[int], cylinders: int, head: int, up: bool) -> list[int]:
    """Seek distances from first principles: FCFS by summing, SSTF by greedy choice, SCAN and C-SCAN
    from the extremes of the requests on either side of the head."""
    fcfs = 0
    position = head
    for cylinder in requests:
        fcfs += abs(cylinder - position)
        position = cylinder

    sstf = 0
    position = head
    waiting = list(enumerate(requests))
    while waiting:
        k, cylinder = min(waiting, key=lambda item: (abs(item[1] - position), item[0]))
        waiting.remove((k, cylinder))
        sstf += abs(cylinder - position)
        position = cylinder

    top = cylinders - 1
    if up:
        ahead = [c for c in requests if c >= head]
        behind = [c for c in requests if c < head]
        scan = max(ahead) - head if not behind else (top - head) + (top - min(behind))
        cscan = max(ahead) - head if not behind else (top - head) + top + max(behind)
    else:
        ahead = [c for c in requests if c <= head]
        behind = [c for c in requests if c > head]
        scan = head - min(ahead) if not behind else head + max(behind)
        cscan = head - min(ahead) if not behind else head + top + (top - min(behind))
    return [fcfs, sstf, scan, cscan]


@st.composite
def disk_cases(draw):
    cylinders = draw(st.integers(2, 200))
    requests = draw(st.lists(st.integers(0, cylinders - 1), min_size=1, max_size=12))
    return requests, cylinders, draw(st.integers(0, cylinders - 1)), draw(st.booleans())


@given(disk_cases())
@example(([98, 183, 37, 122, 14, 124, 65, 67], 200, 53, False))
@example(([98, 183, 37, 122, 14, 124, 65, 67], 200, 53, True))
def test_disk_scheduling_seeks_match_first_principles(case):
    requests, cylinders, head, up = case
    direction = elevator_disk_scheduling.UP if up else elevator_disk_scheduling.DOWN
    seeks = elevator_disk_scheduling.compare(requests, cylinders, head, direction, Tracer.none())
    assert seeks == reference_seeks(requests, cylinders, head, up)


def test_disk_scheduling_textbook_totals():
    seeks = elevator_disk_scheduling.compare([98, 183, 37, 122, 14, 124, 65, 67], 200, 53,
                                             elevator_disk_scheduling.DOWN, Tracer.none())
    assert seeks == [640, 236, 236, 386]


@given(disk_cases())
def test_disk_scheduling_plots_a_continuous_head(case):
    """Each series starts at the head, and consecutive points are as far apart in cylinders as in distance."""
    requests, cylinders, head, up = case
    direction = elevator_disk_scheduling.UP if up else elevator_disk_scheduling.DOWN
    trace = events(elevator_disk_scheduling.compare, requests, cylinders, head, direction)
    for policy in elevator_disk_scheduling.POLICIES:
        points = [(e["x"], e["y"]) for e in trace if e["op"] == "plot.add" and e["series"] == policy]
        assert points[0] == (0, head)
        for (x0, y0), (x1, y1) in itertools.pairwise(points):
            assert x1 - x0 == abs(y1 - y0)


# -- token bucket ----------------------------------------------------------------------


def reference_bucket(capacity: int, rate: int, requests: list[int]) -> list[int]:
    tokens = capacity
    accepted = []
    for arriving in requests:
        tokens = min(capacity, tokens + rate)
        let_in = min(tokens, arriving)
        tokens -= let_in
        accepted.append(let_in)
    return accepted


bucket_strategy = st.tuples(st.integers(1, 8), st.integers(0, 4), st.lists(st.integers(0, 6), max_size=30))


@given(bucket_strategy)
def test_token_bucket_matches_the_arithmetic(case):
    capacity, rate, requests = case
    assert token_bucket.limit(capacity, rate, requests, Tracer.none()) == reference_bucket(capacity, rate, requests)


@given(bucket_strategy)
def test_token_bucket_never_lets_more_through_than_capacity_plus_refills(case):
    capacity, rate, requests = case
    accepted = token_bucket.limit(capacity, rate, requests, Tracer.none())
    for start in range(len(accepted)):
        for end in range(start + 1, len(accepted) + 1):
            assert sum(accepted[start:end]) <= capacity + rate * (end - start)


def test_token_bucket_burst_is_capped_by_the_bucket():
    traffic = [2, 1, 0, 0, 0, 0, 9, 2, 2, 1, 0, 0, 0, 4, 1, 1]
    assert token_bucket.limit(6, 1, traffic, Tracer.none())[6] == 6
    assert token_bucket.limit(2, 1, traffic, Tracer.none())[6] == 2


def test_random_inputs_from_the_fuzzers_run():
    """The fuzz generators produce inputs every topic accepts."""
    from algoviz import Prng
    from fuzzing import GENERATORS

    for topic in ["arc-cache", "bankers-algorithm", "deadlock-detection", "bakery-algorithm",
                  "buddy-allocator", "elevator-disk-scheduling", "token-bucket"]:
        generate = GENERATORS[f"systems/{topic}"]
        module = __import__(f"topics.systems.{topic.replace('-', '_')}", fromlist=["run"])
        for seed in range(15):
            module.run(json.loads(json.dumps(generate(Prng(seed)))), Tracer.none())
