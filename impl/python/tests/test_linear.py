"""Linear structures checked against Python's own list."""

from hypothesis import given
from hypothesis import strategies as st

from algoviz import Tracer
from topics.linear.singly_linked_list import SinglyLinkedList

values = st.integers(0, 6)
operations = st.lists(
    st.one_of(
        st.tuples(st.sampled_from(["push_front", "push_back", "find", "remove"]), values),
        st.tuples(st.just("insert_after"), values, values),
        st.tuples(st.just("reverse")),
    ),
    max_size=30,
)


@given(operations)
def test_singly_linked_list_matches_a_python_list(operations):
    items = SinglyLinkedList(Tracer.none())
    model: list[int] = []
    for name, *args in operations:
        if name == "push_front":
            items.push_front(args[0])
            model.insert(0, args[0])
        elif name == "push_back":
            items.push_back(args[0])
            model.append(args[0])
        elif name == "find":
            node = items.find(args[0])
            assert (node is not None) == (args[0] in model)
            assert node is None or node.peek() == args[0]
        elif name == "insert_after":
            inserted = items.insert_after(args[0], args[1])
            assert inserted == (args[0] in model)
            if inserted:
                model.insert(model.index(args[0]) + 1, args[1])
        elif name == "remove":
            removed = items.remove(args[0])
            assert removed == (args[0] in model)
            if removed:
                model.remove(args[0])
        else:
            items.reverse()
            model.reverse()
        assert items.to_list() == model
        assert (items.head.peek(), items.tail.peek()) == (model[0], model[-1]) if model else items.head is items.tail is None
        assert items.tail is None or items.tail.next is None


# -- LRU cache -------------------------------------------------------------------------

from collections import OrderedDict  # noqa: E402

from topics.linear.lru_cache import LruCache  # noqa: E402

cache_keys = st.integers(0, 7)
cache_operations = st.lists(
    st.one_of(
        st.tuples(st.just("get"), cache_keys),
        st.tuples(st.just("put"), cache_keys, st.integers(0, 99)),
    ),
    max_size=40,
)


@given(st.integers(1, 4), st.integers(1, 6), cache_operations)
def test_lru_cache_matches_an_ordered_dict(capacity, buckets, operations):
    cache = LruCache(Tracer.none(), capacity, buckets)
    model: OrderedDict[int, int] = OrderedDict()  # least recently used first
    for name, *args in operations:
        if name == "get":
            if args[0] in model:
                model.move_to_end(args[0])
            assert cache.get(args[0]) == model.get(args[0])
        else:
            cache.put(args[0], args[1])
            model[args[0]] = args[1]
            model.move_to_end(args[0])
            if len(model) > capacity:
                model.popitem(last=False)
        assert cache.keys() == list(reversed(model))
        assert sorted(cache.items()) == sorted(model.items())
        assert cache.size == len(model) <= capacity
        # The list reads the same backwards, and every table entry is paired with the node holding its key.
        backwards = []
        node = cache.tail
        while node is not None:
            backwards.append(node.peek())
            node = node.prev
        assert backwards == list(model)
        assert (cache.head is None) == (cache.tail is None) == (not model)
        for bucket in range(cache.table.count()):
            assert len(cache.node_at[bucket]) == cache.table.size(bucket)
            for i in range(cache.table.size(bucket)):
                assert cache.node_at[bucket][i].peek() == cache.table.peek_key(bucket, i)
                assert cache.table.peek_key(bucket, i) % cache.table.count() == bucket
