"""Hashing topics checked against Python's own set."""

from hypothesis import given
from hypothesis import strategies as st

from algoviz import Tracer
from topics.hashing.hash_table_chaining import ChainedHashSet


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
