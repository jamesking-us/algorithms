"""Cuckoo hashing, consistent hashing, the Count-Min sketch, HyperLogLog, the LFU cache and
the rope, each checked against an independent model."""

import io
import json

from hypothesis import example, given
from hypothesis import strategies as st

from algoviz import Tracer
from topics.hashing.consistent_hashing import RING, HashRing, hash_of, in_arc, position_of
from topics.hashing.cuckoo_hashing import CuckooHashSet


def events_of(out: io.StringIO) -> list[dict]:
    """The events written to a tracer's output since it was last emptied."""
    events = [json.loads(line) for line in out.getvalue().splitlines()]
    out.seek(0)
    out.truncate()
    return events


# -- cuckoo hashing --------------------------------------------------------------------


# Few buckets and keys up to 60, so shared homes, long chains of evictions and rebuilds all occur.
@given(
    st.integers(1, 6),
    st.lists(st.tuples(st.sampled_from(["add", "add", "contains", "remove"]), st.integers(0, 60)), max_size=60),
)
# 11, 36 and 61 share both homes in tables of 5: the third cannot be placed without a rebuild.
@example(5, [("add", 11), ("add", 36), ("add", 61), ("contains", 11), ("contains", 36), ("contains", 61)])
# One bucket in each table: the third key always forces a rebuild, sometimes two in a row.
@example(1, [("add", 0), ("add", 1), ("add", 2), ("add", 3), ("remove", 1), ("contains", 3)])
def test_cuckoo_hash_set_matches_a_set(buckets, operations):
    out = io.StringIO()
    keys = CuckooHashSet(Tracer(out), buckets)
    model: set[int] = set()
    for name, key in operations:
        events_of(out)
        if name == "add":
            assert keys.add(key) == (key not in model)
            model.add(key)
        elif name == "contains":
            assert keys.contains(key) == (key in model)
            # The whole point: a lookup examines its two homes and nothing else.
            probes = [event for event in events_of(out) if event["op"] == "buckets.probe"]
            assert len(probes) <= 2
        else:
            assert keys.remove(key) == (key in model)
            model.discard(key)
        assert sorted(keys.to_list()) == sorted(model)
        assert keys.count == len(model)
        # Both tables are the same size, a bucket holds at most one key, and every key is in one of its two homes.
        first, second = keys.tables
        assert first.count() == second.count()
        for which, table in enumerate(keys.tables):
            for bucket in range(table.count()):
                assert table.size(bucket) <= 1
                if table.size(bucket) == 1:
                    assert keys.home(which, table.peek_key(bucket, 0)) == bucket


def test_cuckoo_rebuild_keeps_every_key():
    keys = CuckooHashSet(Tracer.none(), 2)
    for key in range(40):
        assert keys.add(key)
    assert sorted(keys.to_list()) == list(range(40))
    assert all(keys.contains(key) for key in range(40))
    assert not keys.contains(40)


# -- consistent hashing ----------------------------------------------------------------

SERVERS = ["A", "B", "C", "D", "E"]
WORDS = st.text(alphabet="abcxyz", min_size=1, max_size=4)


def owner_by_walking(points: dict[int, int], position: int) -> int:
    """Brute force: step clockwise from a position until a server point is met."""
    while position not in points:
        position = (position + 1) % RING
    return points[position]


@given(
    st.integers(1, 3),
    st.lists(
        st.one_of(
            st.tuples(st.sampled_from(["join", "join", "leave"]), st.integers(0, len(SERVERS) - 1)),
            st.tuples(st.sampled_from(["put", "put", "put", "lookup"]), WORDS),
        ),
        max_size=50,
    ),
)
def test_hash_ring_matches_a_walk_round_the_ring(replicas, operations):
    ring = HashRing(Tracer.none(), SERVERS, replicas)
    points: dict[int, int] = {}  # the model: ring position -> server number
    stored: list[str] = []
    for name, what in operations:
        before = {key: owner_by_walking(points, position_of(key)) for key in stored} if points else {}
        if name == "join":
            moved = ring.join(what)
            if what not in points.values():
                for replica in range(1, replicas + 1):
                    position = position_of(f"{SERVERS[what]}_{replica}")
                    while position in points:
                        position = (position + 1) % RING
                    points[position] = what
            after = {key: owner_by_walking(points, position_of(key)) for key in stored}
            changed = [key for key in stored if before and before[key] != after[key]]
            # Only keys that now belong to the new server moved, and the count reported is right.
            assert all(after[key] == what for key in changed)
            assert moved == len(changed)
        elif name == "leave":
            moved = ring.leave(what)
            if what in points.values() and len(set(points.values())) > 1:
                points = {position: server for position, server in points.items() if server != what}
            after = {key: owner_by_walking(points, position_of(key)) for key in stored} if points else {}
            changed = [key for key in stored if before[key] != after[key]]
            # Only the keys of the server that left moved.
            assert all(before[key] == what for key in changed)
            assert moved == len(changed)
        elif not points:
            continue  # nowhere to put a key yet
        elif name == "put":
            assert ring.put(what) == owner_by_walking(points, position_of(what))
            if what not in stored:
                stored.append(what)
        else:
            assert ring.lookup(what) == owner_by_walking(points, position_of(what))

        assert ring.ring_points() == sorted(points.items())
        assert ring.servers == len(set(points.values()))
        holdings = ring.holdings()
        assert sorted(key for held in holdings for key in held) == sorted(stored)
        for server, held in enumerate(holdings):
            assert all(owner_by_walking(points, position_of(key)) == server for key in held)


def test_ring_hash_spreads_names_over_the_ring():
    # Names that differ in one character must not land side by side: count how the ring fills.
    names = [f"user{n}" for n in range(64 * 50)]
    counts = [0] * RING
    for name in names:
        assert 0 <= hash_of(name) < 2**32
        counts[position_of(name)] += 1
    assert min(counts) >= 25 and max(counts) <= 80  # 50 expected at each position


@given(st.integers(0, RING - 1), st.integers(0, RING - 1), st.integers(0, RING - 1))
def test_in_arc_matches_stepping_round(position, before, upto):
    steps = []
    at = before
    while True:
        at = (at + 1) % RING
        steps.append(at)
        if at == upto:
            break
    assert in_arc(position, before, upto) == (position in steps)
