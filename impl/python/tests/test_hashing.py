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
