"""Cuckoo hashing, consistent hashing, the Count-Min sketch, HyperLogLog, the LFU cache and
the rope, each checked against an independent model."""

import io
import json

from hypothesis import example, given
from hypothesis import strategies as st

from algoviz import Tracer
from topics.hashing.consistent_hashing import RING, HashRing, hash_of, in_arc, position_of
from topics.hashing.cuckoo_hashing import CuckooHashSet
from topics.hashing import count_min_sketch as sketch_module
from topics.hashing.count_min_sketch import CountMinSketch
from topics.hashing.hyperloglog import HyperLogLog
from topics.hashing.hyperloglog import hash_of as hyperloglog_hash
from topics.linear.lfu_cache import LfuCache
from topics.linear.rope import Rope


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


# -- Count-Min sketch ------------------------------------------------------------------

SKETCH_WORDS = [a + b for a in "abcxyz" for b in ["", "a", "b", "x", "y"]]  # 30 short words


def column_by_definition(row: int, word: str, columns: int) -> int:
    """The row's hash function worked out again from its definition, with Python's big integers."""
    code = 0
    for letter in word:
        code = (code * 31 + ord(letter)) % 2**31
    return (sketch_module.A[row] * code + sketch_module.B[row]) % (2**31 - 1) % columns


# Narrow tables and few words, so that collisions in every row are common.
@given(
    st.integers(1, 4),
    st.integers(1, 10),
    st.lists(st.tuples(st.sampled_from(["add", "add", "add", "estimate"]), st.sampled_from(SKETCH_WORDS)), max_size=60),
)
# One column: every word shares every counter, and each estimate is the length of the stream.
@example(3, 1, [("add", "a"), ("add", "b"), ("add", "a"), ("estimate", "a"), ("estimate", "x")])
def test_count_min_sketch_matches_exact_counters(rows, columns, operations):
    out = io.StringIO()
    sketch = CountMinSketch(Tracer(out), rows, columns)
    truth: dict[str, int] = {}
    model = [[0] * columns for _ in range(rows)]  # each counter is the sum of the counts of the words sent to it
    added = 0
    for name, word in operations:
        events_of(out)
        where = [column_by_definition(row, word, columns) for row in range(rows)]
        assert [sketch.column(row, word) for row in range(rows)] == where
        if name == "add":
            sketch.add(word)
            truth[word] = truth.get(word, 0) + 1
            added += 1
            for row in range(rows):
                model[row][where[row]] += 1
            written = [(e["r"], e["c"]) for e in events_of(out) if e["op"] == "grid.set"]
            assert written == [(row, where[row]) for row in range(rows)]  # one counter in each row, no others
        else:
            estimate = sketch.estimate(word)
            ops = [e["op"] for e in events_of(out)]
            assert ops.count("grid.get") == rows and "grid.set" not in ops
            assert estimate == min(model[row][where[row]] for row in range(rows))
            count = truth.get(word, 0)
            assert count <= estimate <= added  # never too low; at worst the whole stream
            # Too high by no more than the occurrences of the other words in its least crowded counter.
            others = [
                sum(n for other, n in truth.items() if other != word and column_by_definition(row, other, columns) == where[row])
                for row in range(rows)
            ]
            assert estimate - count == min(others)
        assert sketch.to_lists() == model
        assert all(sum(counters) == added for counters in sketch.to_lists())  # every add counts once in each row


def test_count_min_rows_use_different_hash_functions():
    # If two rows agreed on which words collide, the second row would add nothing. Over 30 words in
    # 8 columns each row has dozens of colliding pairs; few pairs collide in two rows, and none in all four.
    columns = 8
    pairs = [(v, w) for i, v in enumerate(SKETCH_WORDS) for w in SKETCH_WORDS[i + 1 :]]
    colliding = [
        {pair for pair in pairs if column_by_definition(row, pair[0], columns) == column_by_definition(row, pair[1], columns)}
        for row in range(4)
    ]
    for row in range(4):
        assert 35 <= len(colliding[row]) <= 75  # 435 pairs, one in eight expected: about 54
        counts = [0] * columns
        for word in SKETCH_WORDS:
            counts[column_by_definition(row, word, columns)] += 1
        assert max(counts) <= 6  # no column takes much more than its share of 30 / 8
        for other in range(row + 1, 4):
            assert len(colliding[row] & colliding[other]) <= 10  # about 54 / 8 expected of independent rows
    assert not (colliding[0] & colliding[1] & colliding[2] & colliding[3])


def test_count_min_narrower_table_is_never_better():
    # The catalog's stream: every estimate from 4 columns is at least the estimate from 8, and some are worse.
    stream = "cat dog cat owl ant cat dog fox cat owl hen dog cat rat owl dog elk cat".split()
    wide = CountMinSketch(Tracer(io.StringIO()), 3, 8)
    narrow = CountMinSketch(Tracer(io.StringIO()), 3, 4)
    for word in stream:
        wide.add(word)
        narrow.add(word)
    wide_estimates = [wide.estimate(word) for word in sorted(set(stream))]
    narrow_estimates = [narrow.estimate(word) for word in sorted(set(stream))]
    exact = [stream.count(word) for word in sorted(set(stream))]
    assert all(e <= w <= n for e, w, n in zip(exact, wide_estimates, narrow_estimates))
    assert sum(wide_estimates) - sum(exact) < sum(narrow_estimates) - sum(exact)


# -- HyperLogLog -----------------------------------------------------------------------


def registers_by_definition(items: list[int], index_bits: int) -> list[int]:
    """The registers worked out from the binary digits of each hash, written as text."""
    registers = [0] * 2**index_bits
    for item in items:
        digits = format(hyperloglog_hash(item), "016b")
        index = int(digits[:index_bits], 2)
        rest = digits[index_bits:]
        rank = rest.index("1") + 1 if "1" in rest else len(rest) + 1
        registers[index] = max(registers[index], rank)
    return registers


@given(st.integers(4, 6), st.lists(st.integers(0, 5000), max_size=80))
def test_hyperloglog_registers_hold_the_largest_rank_seen(index_bits, items):
    out = io.StringIO()
    counter = HyperLogLog(Tracer(out), index_bits)
    for count, item in enumerate(items):
        before = counter.to_list()
        expected = counter.raises(item)
        events_of(out)
        counter.add(item)
        writes = [e for e in events_of(out) if e["op"] == "array.set"]
        assert (len(writes) == 1) == expected
        assert counter.to_list() == registers_by_definition(items[: count + 1], index_bits)
        assert all(new >= old for old, new in zip(before, counter.to_list()))  # a register never goes down
    # The registers depend on which items were seen, not on their order or on how often each came.
    again = HyperLogLog(Tracer(io.StringIO()), index_bits)
    for item in sorted(set(items)) + items:
        again.add(item)
    assert again.to_list() == counter.to_list()
    assert again.estimate() == counter.estimate()


def test_hyperloglog_hash_bits_look_like_coin_tosses():
    hashes = [hyperloglog_hash(item) for item in range(4096)]
    assert all(0 <= h < 2**16 for h in hashes)
    for bit in range(16):
        ones = sum((h >> bit) & 1 for h in hashes)
        assert 1950 <= ones <= 2150  # 2048 expected
    for index_bits, low, high in ((4, 220, 290), (5, 95, 160), (6, 40, 90)):
        counts = [0] * 2**index_bits
        for h in hashes:
            counts[h >> (16 - index_bits)] += 1
        assert low <= min(counts) and max(counts) <= high  # 256, 128 and 64 expected
    # Half the hashes have rank 1, a quarter rank 2, an eighth rank 3: what the estimate relies on.
    ranks = [0] * 14
    for h in hashes:
        ranks[13 - (h & 4095).bit_length()] += 1
    assert 1950 <= ranks[1] <= 2150 and 950 <= ranks[2] <= 1100 and 450 <= ranks[3] <= 600


# The family of streams: `count` consecutive numbers from `start`. Every one of the 3 x 1001 x 301 cases
# was checked against this tolerance beforehand, so the test cannot fail by an unlucky draw.
@given(st.integers(4, 6), st.integers(0, 1000), st.integers(0, 300))
@example(4, 400, 100)  # 16 registers at their worst on 100 items: an estimate of 190
@example(6, 0, 0)
def test_hyperloglog_estimate_is_near_the_distinct_count(index_bits, start, count):
    counter = HyperLogLog(Tracer(io.StringIO()), index_bits)
    for item in range(start, start + count):
        counter.add(item)
        counter.add(start)  # repeats make no difference
    estimate = counter.estimate()
    assert count // 3 - 2 <= estimate <= 3 * count + 8
    if count == 0:
        assert estimate == 0


def test_hyperloglog_more_registers_are_closer_on_the_whole():
    # 40 fixed streams of 200 different numbers: the total error with 64 registers is under half that with 16.
    errors = {4: 0, 6: 0}
    for index_bits in errors:
        for start in range(0, 4000, 100):
            counter = HyperLogLog(Tracer(io.StringIO()), index_bits)
            for item in range(start, start + 200):
                counter.add(item)
            errors[index_bits] += abs(counter.estimate() - 200)
    assert 2 * errors[6] < errors[4]


# -- LFU cache -------------------------------------------------------------------------

LFU_OPERATIONS = st.lists(
    st.one_of(
        st.tuples(st.just("get"), st.integers(0, 7)),
        st.tuples(st.just("put"), st.integers(0, 7), st.integers(0, 99)),
    ),
    max_size=50,
)


@given(st.integers(1, 4), st.integers(1, 6), LFU_OPERATIONS)
# Keys 1 and 2 tie on two uses; 3 is newer: 4 evicts 3, the only key used once, then 5 evicts 4.
@example(3, 5, [("put", 1, 0), ("put", 2, 0), ("get", 1), ("get", 2), ("put", 3, 0), ("put", 4, 0), ("put", 5, 0)])
def test_lfu_cache_matches_a_model_that_searches(capacity, buckets, operations):
    cache = LfuCache(Tracer.none(), capacity, buckets)
    # key -> [value, uses, time of last use]; the victim is the key with the fewest uses, then the oldest use.
    model: dict[int, list[int]] = {}
    for time, (name, *args) in enumerate(operations):
        key = args[0]
        if name == "get":
            expected = None
            if key in model:
                expected = model[key][0]
                model[key][1] += 1
                model[key][2] = time
            assert cache.get(key) == expected
        else:
            cache.put(key, args[1])
            if key in model:
                model[key] = [args[1], model[key][1] + 1, time]
            else:
                if len(model) == capacity:
                    victim = min(model, key=lambda k: (model[k][1], model[k][2]))
                    del model[victim]
                model[key] = [args[1], 1, time]
        assert sorted(cache.items()) == sorted((k, entry[0]) for k, entry in model.items())
        assert cache.size == len(model) <= capacity
        # Each list holds the keys with its number of uses, from the least to the most recently used.
        lists = cache.keys_by_use()
        for uses, keys in enumerate(lists, start=1):
            assert keys == sorted((k for k in model if model[k][1] == uses), key=lambda k: model[k][2])
        assert sum(len(keys) for keys in lists) == len(model)
        if model:
            assert cache.least == min(entry[1] for entry in model.values())
        # Every list reads the same backwards along the parent links, and every entry is beside its own node.
        for header, last in zip(cache.headers, cache.last):
            backwards = []
            node = last
            while node is not header:
                backwards.append(node.peek())
                node = node.parent
            assert list(reversed(backwards)) == lists[cache.headers.index(header)]
        for bucket in range(cache.table.count()):
            for i in range(cache.table.size(bucket)):
                key = cache.table.peek_key(bucket, i)
                assert cache.node_at[bucket][i].peek() == key
                assert cache.uses_at[bucket][i] == model[key][1]


def test_lfu_cache_keeps_a_hot_key_through_a_scan():
    # LRU would evict 1 when 4 arrives, since 2 and 3 were used after it; LFU evicts 2.
    cache = LfuCache(Tracer.none(), 3, 5)
    cache.put(1, 10)
    cache.get(1)
    cache.get(1)
    for key in (2, 3, 4):
        cache.put(key, key * 10)
    assert cache.get(1) == 10
    assert cache.get(2) is None


# -- rope ------------------------------------------------------------------------------

ROPE_PIECES = st.lists(st.text(alphabet="abcxyz_", min_size=1, max_size=5), max_size=7)


@st.composite
def rope_cases(draw):
    """Starting pieces and operations whose positions are valid for the text at that moment."""
    pieces = draw(ROPE_PIECES)
    length = sum(len(piece) for piece in pieces)
    operations = []
    for _ in range(draw(st.integers(0, 12))):
        kind = draw(st.sampled_from(["index", "concat", "split", "insert", "delete"]))
        if kind == "index" and length > 0:
            operations.append(("index", draw(st.integers(0, length - 1))))
        elif kind == "concat":
            more = draw(ROPE_PIECES)
            operations.append(("concat", more))
            length += sum(len(piece) for piece in more)
        elif kind == "split":
            at = draw(st.integers(0, length))
            operations.append(("split", at))
            length = at
        elif kind == "insert":
            at = draw(st.integers(0, length))
            piece = draw(st.text(alphabet="abcxyz_", min_size=1, max_size=5))
            operations.append(("insert", at, piece))
            length += len(piece)
        elif kind == "delete":
            start = draw(st.integers(0, length))
            end = draw(st.integers(start, length))
            operations.append(("delete", start, end))
            length -= end - start
    return pieces, operations


def check_rope_tree(rope: Rope, node) -> int:
    """Check the weights under a node and return how many characters are there."""
    if node is None:
        return 0
    if node.left is None:
        assert node.right is None
        assert node.peek() == len(rope.text[node.id]) > 0
        return node.peek()
    assert node.right is not None
    left = check_rope_tree(rope, node.left)
    assert node.peek() == left  # the weight: the characters under the left child
    return left + check_rope_tree(rope, node.right)


def nodes_under(node) -> set[int]:
    if node is None:
        return set()
    return {node.id} | nodes_under(node.left) | nodes_under(node.right)


@given(rope_cases())
@example((["Hello_", "my_", "na", "me_i", "s", "_Simon"], [("delete", 5, 13), ("index", 6)]))
@example((["ab"], [("split", 0), ("insert", 0, "x"), ("delete", 0, 1), ("concat", ["yz"]), ("index", 1)]))
def test_rope_matches_a_string(case):
    pieces, operations = case
    out = io.StringIO()
    rope = Rope(Tracer(out), pieces)
    model = "".join(pieces)
    live: set[int] = set()  # the nodes added and not yet freed, according to the trace

    def follow_trace():
        for event in events_of(out):
            if event["op"] == "nodes.add":
                live.add(event["node"])
            elif event["op"] == "nodes.free":
                assert event["node"] in live  # nothing is freed twice
                live.remove(event["node"])

    for name, *args in operations:
        cut_off = None
        if name == "index":
            assert rope.index(args[0]) == model[args[0]]
        elif name == "concat":
            rope.concat(args[0])
            model += "".join(args[0])
        elif name == "split":
            cut_off = rope.split(args[0])
            assert rope.string_under(cut_off) == model[args[0] :]
            model = model[: args[0]]
        elif name == "insert":
            rope.insert(args[0], args[1])
            model = model[: args[0]] + args[1] + model[args[0] :]
        else:
            rope.delete(args[0], args[1])
            model = model[: args[0]] + model[args[1] :]
        assert rope.to_string() == model
        assert check_rope_tree(rope, rope.root) == len(model)
        check_rope_tree(rope, cut_off)
        follow_trace()
        # Every node still allocated belongs to the rope or to the part just cut off: none is lost.
        assert live == nodes_under(rope.root) | nodes_under(cut_off)
        rope.discard(cut_off)
        follow_trace()
        assert live == nodes_under(rope.root)


def test_rope_concatenation_copies_no_text():
    rope = Rope(Tracer.none(), ["ab", "cd"])
    before = rope.root
    rope.concat(["ef"])
    assert rope.root.left is before  # the old tree hangs, whole, under one new root
    assert rope.root.peek() == 4
    assert rope.to_string() == "abcdef"
