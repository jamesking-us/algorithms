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


# -- doubly linked list --------------------------------------------------------------

from topics.linear.doubly_linked_list import DoublyLinkedList

doubly_linked_operations = st.lists(
    st.one_of(
        st.tuples(st.sampled_from(["push_front", "push_back", "remove"]), values),
        st.tuples(st.sampled_from(["pop_front", "pop_back"])),
        st.tuples(st.just("insert_after"), values, values),
    ),
    max_size=30,
)


@given(doubly_linked_operations)
def test_doubly_linked_list_matches_a_python_list(operations):
    items = DoublyLinkedList(Tracer.none())
    model: list[int] = []
    for name, *args in operations:
        if name == "push_front":
            items.push_front(args[0])
            model.insert(0, args[0])
        elif name == "push_back":
            items.push_back(args[0])
            model.append(args[0])
        elif name == "pop_front":
            assert items.pop_front() == (model.pop(0) if model else None)
        elif name == "pop_back":
            assert items.pop_back() == (model.pop() if model else None)
        elif name == "insert_after":
            inserted = items.insert_after(args[0], args[1])
            assert inserted == (args[0] in model)
            if inserted:
                model.insert(model.index(args[0]) + 1, args[1])
        else:
            removed = items.remove(args[0])
            assert removed == (args[0] in model)
            if removed:
                model.remove(args[0])
        assert items.to_list() == model
        # The prev links must tell the same story backwards.
        backwards = []
        node = items.tail
        while node is not None:
            backwards.append(node.peek())
            node = node.prev
        assert backwards == model[::-1]
        assert items.head is None or items.head.prev is None
        assert items.tail is None or items.tail.next is None


# -- queue ---------------------------------------------------------------------------

import collections

from topics.linear.queue import Queue

queue_operations = st.lists(
    st.one_of(st.tuples(st.just("enqueue"), values), st.tuples(st.sampled_from(["dequeue", "peek"]))),
    max_size=30,
)


@given(queue_operations)
def test_queue_matches_a_collections_deque(operations):
    queue = Queue(Tracer.none())
    model: collections.deque[int] = collections.deque()
    for name, *args in operations:
        if name == "enqueue":
            queue.enqueue(args[0])
            model.append(args[0])
        elif name == "dequeue":
            assert queue.dequeue() == (model.popleft() if model else None)
        else:
            assert queue.peek() == (model[0] if model else None)
        assert queue.to_list() == list(model)
        if model:
            assert queue.back.peek() == model[-1] and queue.back.next is None
        else:
            assert queue.front is None and queue.back is None


# -- stack ---------------------------------------------------------------------------

from topics.linear.stack import Stack

capacities = st.integers(0, 5)
stack_operations = st.lists(
    st.one_of(st.tuples(st.just("push"), values), st.tuples(st.sampled_from(["pop", "peek"]))),
    max_size=30,
)


@given(capacities, stack_operations)
def test_stack_matches_a_python_list(capacity, operations):
    stack = Stack(Tracer.none(), capacity)
    model: list[int] = []
    for name, *args in operations:
        if name == "push":
            fits = len(model) < capacity
            assert stack.push(args[0]) == fits  # a push onto a full stack is refused
            if fits:
                model.append(args[0])
        elif name == "pop":
            assert stack.pop() == (model.pop() if model else None)
        else:
            assert stack.peek() == (model[-1] if model else None)
        assert stack.to_list() == model
        assert stack.top == len(model) - 1


# -- circular buffer -----------------------------------------------------------------

from topics.linear.circular_buffer import CircularBuffer

buffer_operations = st.lists(
    st.one_of(st.tuples(st.just("enqueue"), values), st.tuples(st.just("dequeue"))),
    max_size=40,
)


@given(capacities, buffer_operations)
def test_circular_buffer_matches_a_collections_deque(capacity, operations):
    buffer = CircularBuffer(Tracer.none(), capacity)
    model: collections.deque[int] = collections.deque()
    for name, *args in operations:
        if name == "enqueue":
            fits = len(model) < capacity
            assert buffer.enqueue(args[0]) == fits  # an enqueue into a full buffer is refused
            if fits:
                model.append(args[0])
        else:
            assert buffer.dequeue() == (model.popleft() if model else None)
        assert buffer.to_list() == list(model)
        assert buffer.count == len(model)
        if capacity:
            assert 0 <= buffer.head < capacity
            assert buffer.tail == (buffer.head + buffer.count) % capacity


# -- deque ---------------------------------------------------------------------------

from topics.linear.deque import Deque

deque_operations = st.lists(
    st.one_of(
        st.tuples(st.sampled_from(["push_front", "push_back"]), values),
        st.tuples(st.sampled_from(["pop_front", "pop_back"])),
    ),
    max_size=40,
)


@given(capacities, deque_operations)
def test_deque_matches_a_collections_deque(capacity, operations):
    deque = Deque(Tracer.none(), capacity)
    model: collections.deque[int] = collections.deque()
    for name, *args in operations:
        if name == "push_front":
            fits = len(model) < capacity
            assert deque.push_front(args[0]) == fits  # a push onto a full deque is refused
            if fits:
                model.appendleft(args[0])
        elif name == "push_back":
            fits = len(model) < capacity
            assert deque.push_back(args[0]) == fits
            if fits:
                model.append(args[0])
        elif name == "pop_front":
            assert deque.pop_front() == (model.popleft() if model else None)
        else:
            assert deque.pop_back() == (model.pop() if model else None)
        assert deque.to_list() == list(model)
        assert deque.count == len(model)
        if capacity:
            assert 0 <= deque.front < capacity
            assert deque.back == (deque.front + deque.count) % capacity


# -- static array --------------------------------------------------------------------

from topics.linear.static_array import StaticArray

indices = st.integers(-1, 7)
filled_arrays = st.integers(0, 6).flatmap(
    lambda capacity: st.tuples(st.just(capacity), st.lists(values, max_size=capacity))
)
array_operations = st.lists(
    st.one_of(
        st.tuples(st.sampled_from(["get", "remove"]), indices),
        st.tuples(st.just("insert"), indices, values),
    ),
    max_size=30,
)


@given(filled_arrays, array_operations)
def test_static_array_matches_a_python_list(filled, operations):
    capacity, initial = filled
    array = StaticArray(Tracer.none(), capacity, initial)
    model = list(initial)
    for name, index, *args in operations:
        if name == "get":
            assert array.get(index) == (model[index] if 0 <= index < len(model) else None)
        elif name == "insert":
            allowed = len(model) < capacity and 0 <= index <= len(model)
            assert array.insert(index, args[0]) == allowed  # refused when full or out of range
            if allowed:
                model.insert(index, args[0])
        else:
            assert array.remove(index) == (model.pop(index) if 0 <= index < len(model) else None)
        assert array.to_list() == model
        assert array.size == len(model)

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


# -- Dynamic array ---------------------------------------------------------------------

from topics.linear.dynamic_array import DynamicArray, largest_capacity  # noqa: E402

growth = st.one_of(
    st.tuples(st.integers(2, 3), st.just(0)),  # multiply the capacity
    st.tuples(st.just(0), st.integers(1, 3)),  # add a fixed number of slots
)
dynamic_operations = st.lists(
    st.one_of(
        st.tuples(st.just("append"), st.integers(0, 99)),
        st.tuples(st.just("pop")),
        st.tuples(st.just("get"), st.integers(0, 40)),
    ),
    max_size=60,
)


@given(st.integers(1, 4), growth, st.sampled_from([0, 2, 4]), dynamic_operations)
def test_dynamic_array_matches_a_python_list(capacity, growth, shrink_at, operations):
    factor, add = growth
    operations = [list(operation) for operation in operations]
    largest = largest_capacity(operations, capacity, factor, add, shrink_at)
    items = DynamicArray(Tracer.none(), capacity, factor, add, shrink_at, largest)
    model: list[int] = []
    for name, *args in operations:
        if name == "append":
            items.append(args[0])
            model.append(args[0])
        elif name == "pop":
            if model:
                assert items.pop() == model.pop()
        elif args[0] < len(model):
            assert items.get(args[0]) == model[args[0]]
        assert items.to_list() == model
        assert items.size == len(model) <= items.capacity <= largest
        assert items.capacity >= 1


@given(st.integers(1, 200))
def test_doubling_copies_fewer_than_twice_the_appends(count):
    operations = [["append", i] for i in range(count)]
    items = DynamicArray(Tracer.none(), 1, 2, 0, 0, largest_capacity(operations, 1, 2, 0, 0))
    for _, value in operations:
        items.append(value)
    assert items.copies < 2 * count


@given(st.integers(2, 60), st.integers(0, 200))
def test_shrinking_at_a_quarter_never_thrashes(count, extra):
    # Fill, then alternate pop and append at the boundary: no further move may happen.
    operations = [["append", i] for i in range(count)] + [["pop"], ["append", 0]] * extra
    items = DynamicArray(Tracer.none(), 1, 2, 0, 4, largest_capacity(operations, 1, 2, 0, 4))
    for i in range(count):
        items.append(i)
    before = items.copies
    for _ in range(extra):
        items.pop()
        items.append(0)
    assert items.copies - before <= count


# -- Circular linked list --------------------------------------------------------------

from collections import deque  # noqa: E402

from topics.linear.circular_linked_list import CircularLinkedList, josephus  # noqa: E402

ring_operations = st.lists(
    st.one_of(
        st.tuples(st.sampled_from(["push_front", "push_back"]), st.integers(0, 20)),
        st.tuples(st.sampled_from(["rotate", "pop_front"])),
    ),
    max_size=40,
)


def assert_is_a_ring(ring: CircularLinkedList, model: deque[int]) -> None:
    assert ring.to_list() == list(model)
    assert ring.size == len(model)
    assert (ring.tail is None) == (not model)
    if ring.tail is not None:
        # Following next from the tail comes back to it after exactly `size` steps.
        node = ring.tail.next
        for _ in range(ring.size - 1):
            assert node is not ring.tail
            node = node.next
        assert node is ring.tail


@given(ring_operations)
def test_circular_list_matches_a_deque(operations):
    ring = CircularLinkedList(Tracer.none())
    model: deque[int] = deque()
    for name, *args in operations:
        if name == "push_front":
            ring.push_front(args[0])
            model.appendleft(args[0])
        elif name == "push_back":
            ring.push_back(args[0])
            model.append(args[0])
        elif name == "rotate":
            ring.rotate()
            model.rotate(-1)
        else:
            assert ring.pop_front() == (model.popleft() if model else None)
        assert_is_a_ring(ring, model)


@given(st.integers(1, 40), st.integers(1, 9))
def test_josephus_matches_the_recurrence(people, step):
    t = Tracer.none()
    ring = CircularLinkedList(t)
    for person in range(1, people + 1):
        ring.push_back(person)
    out = t.list("removed")
    survivor = josephus(ring, step, out)
    # J(1) = 0, J(n) = (J(n - 1) + k) mod n, counting people from 0.
    expected = 0
    for n in range(2, people + 1):
        expected = (expected + step) % n
    assert survivor == expected + 1
    assert sorted(out.to_list() + [survivor]) == list(range(1, people + 1))
    assert ring.to_list() == [survivor]


# -- Skip list -------------------------------------------------------------------------

from algoviz import Prng  # noqa: E402
from topics.linear.skip_list import LINKS, SkipList  # noqa: E402

skip_operations = st.lists(st.tuples(st.sampled_from(["insert", "contains", "remove"]), st.integers(0, 30)), max_size=60)


@given(st.integers(0, 10_000), st.integers(1, 4), skip_operations)
def test_skip_list_matches_a_sorted_set(seed, max_height, operations):
    items = SkipList(Tracer.none(), max_height, Prng(seed))
    model: set[int] = set()
    for name, key in operations:
        if name == "insert":
            assert items.insert(key) == (key not in model)
            model.add(key)
        elif name == "remove":
            assert items.remove(key) == (key in model)
            model.discard(key)
        else:
            assert items.contains(key) == (key in model)
        assert items.to_list() == sorted(model)
        assert 1 <= items.height <= max_height
        # Every lane is sorted and is a subsequence of the lane below it; lanes above the height are empty.
        below = items.to_list()
        for level in range(1, len(LINKS)):
            lane = []
            node = items.head.child(LINKS[level])
            while node is not None:
                lane.append(node.peek())
                node = node.child(LINKS[level])
            assert lane == sorted(lane)
            assert set(lane) <= set(below)
            if level >= items.height:
                assert lane == []
            below = lane
