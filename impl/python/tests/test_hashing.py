"""Hashing and set topics checked against independent reference implementations."""

from hypothesis import given
from hypothesis import strategies as st

from algoviz import Tracer
from topics.hashing.hash_table_chaining import ChainedHashSet
from topics.hashing.union_find import UnionFind


@given(
    st.integers(1, 6),
    st.lists(st.tuples(st.sampled_from(["add", "add", "contains", "remove"]), st.integers(0, 40)), max_size=80),
)
def test_chained_hash_set_matches_a_set(buckets, operations):
    keys = ChainedHashSet(Tracer.none(), buckets)
    model: set[int] = set()
    for name, key in operations:
        if name == "add":
            assert keys.add(key) == (key not in model)
            model.add(key)
        elif name == "contains":
            assert keys.contains(key) == (key in model)
        else:
            assert keys.remove(key) == (key in model)
            model.discard(key)
        assert sorted(keys.to_list()) == sorted(model)
        assert keys.count == len(model) <= keys.table.count()
        # Every key is in the bucket its hash names, and nowhere else.
        for bucket in range(keys.table.count()):
            for i in range(keys.table.size(bucket)):
                assert keys.bucket_of(keys.table.peek_key(bucket, i)) == bucket


def root_of(parents: list[int | None], x: int) -> int:
    while parents[x] is not None:
        x = parents[x]
    return x


def depth(parents: list[int | None], x: int) -> int:
    """How many links lie between x and the root of its tree."""
    steps = 0
    while parents[x] is not None:
        x = parents[x]
        steps += 1
    return steps


@given(st.data())
def test_union_find_matches_a_list_of_set_labels(data):
    size = data.draw(st.integers(1, 12))
    by_size = data.draw(st.booleans())
    compress = data.draw(st.booleans())
    element = st.integers(0, size - 1)
    operations = data.draw(st.lists(st.tuples(st.sampled_from(["union", "union", "find"]), element, element), max_size=40))

    sets = UnionFind(Tracer.none(), size, by_size, compress)
    label = list(range(size))  # the naive structure: every element carries the name of its set
    for name, a, b in operations:
        if name == "union":
            assert sets.union(a, b) == (label[a] != label[b])
            old, new = label[b], label[a]
            label = [new if x == old else x for x in label]
        else:
            before = sets.parents()
            root = sets.find(a)
            assert root == root_of(before, a)
            after = sets.parents()
            if compress:
                # Every node that was on the path from a now points straight at the root,
                # and nothing else moved.
                path = []
                x = a
                while x != root:
                    path.append(x)
                    x = before[x]
                assert after == [root if x in path else before[x] for x in range(size)]
            else:
                assert after == before

        # Same tree exactly when same label, and every root knows the size of its tree.
        parents = sets.parents()
        roots = [root_of(parents, x) for x in range(size)]
        for x in range(size):
            assert label[roots[x]] == label[x]
            for y in range(size):
                assert (roots[x] == roots[y]) == (label[x] == label[y])
        for r in set(roots):
            assert sets.size_of(r) == roots.count(r)
            if by_size:
                # Union by size: a tree in which some node is h links deep holds at least 2^h elements.
                deepest = max(depth(parents, x) for x in range(size) if roots[x] == r)
                assert 2**deepest <= sets.size_of(r)


@given(st.integers(2, 40))
def test_path_compression_flattens_a_chain(size):
    sets = UnionFind(Tracer.none(), size, by_size=False, compress=True)
    for x in range(size - 1):
        sets.union(x, x + 1)  # both are roots when they are joined, so nothing is compressed yet
    assert depth(sets.parents(), 0) == size - 1
    assert sets.find(0) == size - 1
    assert sets.parents() == [size - 1] * (size - 1) + [None]

# -- open addressing -------------------------------------------------------------------

from hypothesis import example  # noqa: E402

from topics.hashing.hash_table_open_addressing import LinearProbingHashSet  # noqa: E402


# Few distinct keys, so the same key is often removed and added again next to a tombstone.
@given(
    st.integers(1, 8),
    st.lists(st.tuples(st.sampled_from(["add", "add", "contains", "remove"]), st.integers(0, 11)), max_size=80),
)
# 0 and 6 share bucket 0 of 6. Once 0 is removed, 6 must still be found behind the tombstone...
@example(6, [("add", 0), ("add", 6), ("remove", 0), ("contains", 6)])
# ...adding 6 again must not put a second copy in the tombstone...
@example(6, [("add", 0), ("add", 6), ("remove", 0), ("add", 6), ("remove", 6), ("contains", 6)])
# ...and a new key reuses the tombstone without the table counting one more used bucket.
@example(6, [("add", 0), ("add", 6), ("remove", 0), ("add", 12), ("contains", 6), ("contains", 12)])
def test_linear_probing_hash_set_matches_a_set(buckets, operations):
    keys = LinearProbingHashSet(Tracer.none(), buckets)
    model: set[int] = set()
    for name, key in operations:
        if name == "add":
            assert keys.add(key) == (key not in model)
            model.add(key)
        elif name == "contains":
            assert keys.contains(key) == (key in model)
        else:
            assert keys.remove(key) == (key in model)
            model.discard(key)
        table = keys.table
        assert sorted(keys.to_list()) == sorted(model)
        assert keys.count == len(model)
        # A bucket holds one key, or a tombstone, or nothing; and the table never gets more than half used.
        assert all(table.size(bucket) + keys.tombstone[bucket] <= 1 for bucket in range(table.count()))
        assert keys.used == len(model) + sum(keys.tombstone)
        assert 2 * keys.used <= table.count()
        # Walking from a key's home bucket reaches the key before any bucket that was never used.
        for key in model:
            bucket = keys.bucket_of(key)
            while table.size(bucket) == 0 or table.peek_key(bucket, 0) != key:
                assert table.size(bucket) == 1 or keys.tombstone[bucket]
                bucket = (bucket + 1) % table.count()


# -- hash map --------------------------------------------------------------------------

from topics.hashing.hash_map import ChainedHashMap, hash_of  # noqa: E402

# Words this short all have different hash codes, so the map can be compared with a dict of words.
short_words = st.text(alphabet="abc", min_size=1, max_size=3)


@given(st.text(alphabet=st.characters(min_codepoint=97, max_codepoint=122), max_size=20))
def test_hash_is_the_polynomial_reduced_to_31_bits(word):
    polynomial = sum(ord(letter) * 31 ** (len(word) - 1 - k) for k, letter in enumerate(word))
    assert hash_of(word) == polynomial % 2**31


map_operations = st.lists(st.tuples(st.sampled_from(["increment", "increment", "get"]), short_words), max_size=60)


@given(st.integers(1, 6), map_operations)
def test_chained_hash_map_matches_a_dict(buckets, operations):
    counts = ChainedHashMap(Tracer.none(), buckets)
    model: dict[str, int] = {}
    for name, word in operations:
        if name == "increment":
            model[word] = model.get(word, 0) + 1
            assert counts.increment(word) == model[word]
        else:
            assert counts.get(word) == model.get(word)
        assert sorted(counts.to_list()) == sorted((hash_of(word), count) for word, count in model.items())
        assert counts.count == len(model)
        # Every entry is in the bucket its hash code names.
        for bucket in range(counts.table.count()):
            for i in range(counts.table.size(bucket)):
                assert counts.table.peek_key(bucket, i) % counts.table.count() == bucket


# -- hash set --------------------------------------------------------------------------

from topics.hashing.hash_set import IntHashSet, intersection, unique  # noqa: E402

small_values = st.lists(st.integers(0, 20), max_size=30)


@given(
    st.integers(1, 6),
    st.lists(st.tuples(st.sampled_from(["add", "add", "contains", "remove"]), st.integers(0, 40)), max_size=80),
)
def test_int_hash_set_matches_a_set(buckets, operations):
    keys = IntHashSet(Tracer.none(), buckets)
    model: set[int] = set()
    for name, key in operations:
        if name == "add":
            assert keys.add(key) == (key not in model)
            model.add(key)
        elif name == "contains":
            assert keys.contains(key) == (key in model)
        else:
            assert keys.remove(key) == (key in model)
            model.discard(key)
        assert sorted(keys.to_list()) == sorted(model)
        assert keys.count == len(model)


@given(st.integers(1, 8), small_values)
def test_unique_keeps_first_occurrences(buckets, values):
    t = Tracer.none()
    result = t.list("result")
    unique(t.array("a", values), IntHashSet(t, buckets), result)
    assert result.to_list() == list(dict.fromkeys(values))


@given(st.integers(1, 8), small_values, small_values)
def test_intersection_matches_set_intersection(buckets, a, b):
    t = Tracer.none()
    result = t.list("result")
    intersection(t.array("a", a), t.array("b", b), IntHashSet(t, buckets), result)
    assert result.to_list() == [value for value in dict.fromkeys(b) if value in set(a)]


# -- Bloom filter ----------------------------------------------------------------------

from topics.hashing.bloom_filter import BloomFilter  # noqa: E402


filter_words = st.text(alphabet="abcd", min_size=1, max_size=4)


@given(st.integers(1, 24), st.lists(st.tuples(st.sampled_from(["add", "query", "query"]), filter_words), max_size=60))
def test_bloom_filter_has_no_false_negatives(size, operations):
    words = BloomFilter(Tracer.none(), size)
    added: set[str] = set()
    for name, word in operations:
        if name == "add":
            words.add(word)
            added.add(word)
        elif not words.might_contain(word):
            assert word not in added  # "definitely not" is always right
        # Every added word is still reported, and exactly the bits of the added words are set.
        assert all(words.might_contain(word) for word in added)
        expected = {position for word in added for position in words.positions(word)}
        assert words.to_list() == [int(position in expected) for position in range(size)]


# -- Robin Hood hashing ----------------------------------------------------------------

from topics.hashing.robin_hood_hashing import RobinHoodHashSet  # noqa: E402


@given(
    st.integers(1, 9),
    st.lists(st.tuples(st.sampled_from(["add", "add", "contains", "remove"]), st.integers(0, 40)), max_size=80),
)
def test_robin_hood_set_matches_a_set(buckets, operations):
    keys = RobinHoodHashSet(Tracer.none(), buckets)
    model: set[int] = set()
    for name, key in operations:
        if name == "add":
            full = len(model) == buckets
            assert keys.add(key) == (key not in model and not full)
            if not full:
                model.add(key)
        elif name == "contains":
            assert keys.contains(key) == (key in model)
        else:
            assert keys.remove(key) == (key in model)
            model.discard(key)
        assert sorted(keys.to_list()) == sorted(model)
        table = keys.table
        for bucket in range(buckets):
            if table.size(bucket) == 0:
                continue
            assert table.size(bucket) == 1
            key, distance = table.peek_key(bucket, 0), table.value(bucket, 0)
            # The stored distance is the true one, and no bucket on the way from home is empty.
            assert (keys.home(key) + distance) % buckets == bucket
            assert all(table.size((keys.home(key) + step) % buckets) == 1 for step in range(distance))
            # The key before is never more than one step nearer its home: homes stay in order.
            before = (bucket - 1) % buckets
            if distance > 0:
                assert table.value(before, 0) >= distance - 1


# -- Ordered set -----------------------------------------------------------------------

from topics.hashing.ordered_set import OrderedSet  # noqa: E402


@given(st.lists(st.integers(0, 60), max_size=40), st.lists(st.tuples(st.integers(-2, 62), st.integers(0, 25)), max_size=12))
def test_ordered_set_matches_a_sorted_list(keys, queries):
    t = Tracer.none()
    ordered = OrderedSet(t)
    model: set[int] = set()
    for key in keys:
        assert ordered.add(key) == (key not in model)
        model.add(key)
    in_order = sorted(model)
    assert ordered.to_list() == in_order
    assert ordered.count == len(model)
    assert ordered.first() == (in_order[0] if in_order else None)
    assert ordered.last() == (in_order[-1] if in_order else None)
    for number, (x, width) in enumerate(queries):
        assert ordered.contains(x) == (x in model)
        assert ordered.floor(x) == max((key for key in in_order if key <= x), default=None)
        assert ordered.ceiling(x) == min((key for key in in_order if key >= x), default=None)
        out = t.list(f"result{number}")
        ordered.range(x, x + width, out)
        assert out.to_list() == [key for key in in_order if x <= key <= x + width]
