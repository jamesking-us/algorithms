"""The XOR linked list, sparse set, persistent list, double hashing, quotient filter and SimHash,
each checked against an independent model."""

import io
import json
from collections import Counter

from hypothesis import example, given
from hypothesis import strategies as st

from algoviz import Prng, Tracer
from topics.hashing.double_hashing import DoubleHashingSet
from topics.hashing.quotient_filter import QuotientFilter, fingerprint_of
from topics.hashing.simhash import SimHash, word_hash
from topics.linear.persistent_list import PersistentList
from topics.linear.sparse_set import SparseSet
from topics.linear.xor_linked_list import XorLinkedList


def events_of(out: io.StringIO) -> list[dict]:
    """The events written to a tracer's output since it was last emptied."""
    events = [json.loads(line) for line in out.getvalue().splitlines()]
    out.seek(0)
    out.truncate()
    return events


# -- XOR linked list -------------------------------------------------------------------


xor_operation = st.one_of(
    st.tuples(st.sampled_from(["push_front", "push_back"]), st.integers(0, 50)),
    st.tuples(st.sampled_from(["pop_front", "pop_back", "forward", "backward"])),
    st.tuples(st.just("middle"), st.integers(0, 8)),
)


@given(st.permutations(list(range(1, 9))), st.integers(1, 8), st.lists(xor_operation, max_size=40))
@example(list(range(1, 9)), 2, [("push_back", 1), ("push_back", 2), ("push_back", 3), ("pop_front",), ("push_front", 4)])
def test_xor_linked_list_matches_a_list(order, capacity, operations):
    addresses = [a for a in order if a <= capacity]
    items = XorLinkedList(Tracer.none(), capacity, addresses)
    model: list[int] = []
    for operation in operations:
        name = operation[0]
        if name == "push_front":
            assert items.push_front(operation[1]) == (len(model) < capacity)
            if len(model) < capacity:
                model.insert(0, operation[1])
        elif name == "push_back":
            assert items.push_back(operation[1]) == (len(model) < capacity)
            if len(model) < capacity:
                model.append(operation[1])
        elif name == "pop_front":
            assert items.pop_front() == (model.pop(0) if model else None)
        elif name == "pop_back":
            assert items.pop_back() == (model.pop() if model else None)
        elif name == "forward":
            assert items.forward() == model
        elif name == "backward":
            assert items.backward() == model[::-1]
        else:
            # Resume a walk from a pair of neighbours in the middle: it sees the rest of the list.
            k = operation[1]
            if 0 < k < len(model):
                prev, cur = address_at(items, k - 1), address_at(items, k)
                assert items.walk(prev, cur) == model[k:]
                assert items.walk(cur, prev) == model[k - 1 :: -1]
        assert items.to_list() == model
        assert items.count == len(model)
        # Every link is the xor of the neighbours' addresses, and the ends know their neighbour.
        chain = [address_at(items, k) for k in range(len(model))]
        for k, address in enumerate(chain):
            before = chain[k - 1] if k > 0 else 0
            after = chain[k + 1] if k + 1 < len(chain) else 0
            assert items.memory.value(1, address - 1) == before ^ after
        assert items.head == (chain[0] if chain else 0)
        assert items.tail == (chain[-1] if chain else 0)
        assert sorted(chain + items.free) == sorted(addresses)


def address_at(items: XorLinkedList, k: int) -> int:
    """The address of the node at position k, found by walking from the head, untraced."""
    prev, cur = 0, items.head
    for _ in range(k):
        prev, cur = cur, prev ^ items.memory.value(1, cur - 1)
    return cur


def test_xor_walk_from_strangers_stops():
    items = XorLinkedList(Tracer.none(), 8, [5, 2, 7, 3, 8, 1, 6, 4])
    for value in [12, 7, 31, 5, 18]:
        items.push_back(value)
    # 5 and 7 are not neighbours: the walk lands on an address with no node and stops.
    assert len(items.walk(5, 7)) <= 5
    items.start(2)  # one address alone: only a note, nothing changes
    assert items.to_list() == [12, 7, 31, 5, 18]


# -- sparse set ------------------------------------------------------------------------


@given(
    st.integers(1, 16),
    st.integers(0, 10_000),
    st.lists(
        st.tuples(st.sampled_from(["insert", "insert", "remove", "contains", "clear", "members"]), st.integers(0, 15)),
        max_size=50,
    ),
)
def test_sparse_set_matches_a_set(universe, seed, operations):
    items = SparseSet(Tracer.none(), universe, Prng(seed))
    model: set[int] = set()
    for name, x in operations:
        x %= universe
        if name == "insert":
            assert items.insert(x) == (x not in model)
            model.add(x)
        elif name == "remove":
            assert items.remove(x) == (x in model)
            model.discard(x)
        elif name == "contains":
            assert items.contains(x) == (x in model)
        elif name == "clear":
            items.clear()
            model.clear()
        else:
            assert sorted(items.members()) == sorted(model)
        assert sorted(items.to_list()) == sorted(model)
        # The two arrays agree on every member, and on nothing else.
        for i in range(items.n):
            assert items.sparse.peek(items.dense.peek(i)) == i
        for y in range(universe):
            i = items.sparse.peek(y)
            assert (i < items.n and items.dense.peek(i) == y) == (y in model)


def test_sparse_set_clear_is_one_step():
    out = io.StringIO()
    items = SparseSet(Tracer(out), 10, Prng(3))
    for x in [3, 8, 1, 6]:
        items.insert(x)
    events_of(out)
    items.clear()
    writes = [e for e in events_of(out) if e["op"] in ("array.set", "array.get")]
    assert writes == []
    assert not items.contains(8)


# -- persistent list -------------------------------------------------------------------


persistent_operation = st.tuples(
    st.sampled_from(["set", "insert", "remove", "get"]), st.integers(0, 12), st.integers(0, 6), st.integers(0, 99)
)


@given(st.lists(st.integers(0, 99), max_size=6), st.lists(persistent_operation, max_size=25))
def test_persistent_list_keeps_every_version(values, operations):
    out = io.StringIO()
    lists = PersistentList(Tracer(out), values)
    model: list[list[int]] = [list(values)]
    for name, version, index, value in operations:
        version %= len(model)
        old = model[version]
        events_of(out)
        if name == "get":
            assert lists.get(version, index) == (old[index] if index < len(old) else None)
            continue
        if name == "set":
            made = lists.set(version, index, value)
            valid = index < len(old)
            new = old[:index] + [value] + old[index + 1 :]
            copies = index + 1
        elif name == "insert":
            made = lists.insert(version, index, value)
            valid = index <= len(old)
            new = old[:index] + [value] + old[index:]
            copies = index + 1
        else:
            made = lists.remove(version, index)
            valid = index < len(old)
            new = old[:index] + old[index + 1 :]
            copies = index
        created = [e for e in events_of(out) if e["op"] == "nodes.add"]
        if not valid:
            assert made == -1 and created == []
            continue
        assert made == len(model)
        model.append(new)
        # Path copying: only the nodes up to the change are new; the rest is the old version's own nodes.
        assert len(created) == copies
        old_skip, new_skip = {"set": (index + 1, index + 1), "insert": (index, index + 1), "remove": (index + 1, index)}[name]
        assert node_at(lists, version, old_skip) is node_at(lists, made, new_skip)
        # Every version, old and new, still reads as it did.
        for k, expected in enumerate(model):
            assert lists.values(k) == expected


def node_at(lists: PersistentList, version: int, k: int):
    """The node at position k of a version, or None past its end."""
    node = lists.heads[version]
    for _ in range(k):
        node = node.child("rest") if node is not None else None
    return node


# -- double hashing --------------------------------------------------------------------


@given(
    st.sampled_from([5, 7, 11, 13]),
    st.lists(st.tuples(st.sampled_from(["add", "add", "contains", "remove"]), st.integers(0, 80)), max_size=60),
)
@example(5, [("add", 10), ("add", 15), ("add", 20), ("add", 25), ("add", 30), ("add", 35), ("contains", 40)])
def test_double_hashing_matches_a_set(buckets, operations):
    keys = DoubleHashingSet(Tracer.none(), buckets)
    model: set[int] = set()
    for name, key in operations:
        if name == "add":
            assert keys.add(key) == (key not in model and len(model) < buckets)
            if len(model) < buckets:
                model.add(key)
        elif name == "contains":
            assert keys.contains(key) == (key in model)
        else:
            assert keys.remove(key) == (key in model)
            model.discard(key)
        assert sorted(keys.to_list()) == sorted(model)
        # Each key sits on its own probe sequence, with no empty bucket before it.
        for bucket in range(buckets):
            if keys.table.size(bucket) == 1:
                key = keys.table.peek_key(bucket, 0)
                b = keys.home(key)
                for _ in range(buckets):
                    if b == bucket:
                        break
                    assert keys.table.size(b) == 1 or keys.tombstone[b]
                    b = (b + keys.step(key)) % buckets
                assert b == bucket


def test_double_hashing_steps_cover_the_table():
    for m in [5, 7, 11, 13]:
        keys = DoubleHashingSet(Tracer.none(), m)
        for key in range(200):
            step = keys.step(key)
            assert 1 <= step < m
            assert len({(keys.home(key) + i * step) % m for i in range(m)}) == m


# -- quotient filter -------------------------------------------------------------------


word = st.text(alphabet="abcdefgh", min_size=1, max_size=4)


@given(
    st.integers(1, 3),
    st.integers(1, 4),
    st.lists(st.tuples(st.sampled_from(["add", "add", "query"]), word), max_size=40),
)
@example(3, 4, [("add", "owl"), ("add", "swan"), ("add", "ram"), ("add", "hog"), ("query", "hog"), ("query", "mink")])
@example(3, 4, [("add", "cat"), ("add", "elk"), ("add", "pig"), ("add", "dog"), ("query", "pig"), ("query", "dog")])
def test_quotient_filter_matches_a_set_of_fingerprints(q, r, operations):
    words = QuotientFilter(Tracer.none(), q, r)
    model: set[int] = set()
    for name, w in operations:
        f = fingerprint_of(w, q + r)
        if name == "add":
            assert words.add(w) == (f not in model and len(model) < (1 << q))
            if len(model) < (1 << q):
                model.add(f)
        else:
            # No false negatives, and a positive only for a stored fingerprint.
            assert words.might_contain(w) == (f in model)
        assert sorted(words.fingerprints()) == sorted(model)
        assert words.count == len(model)


def test_quotient_filter_false_positive():
    words = QuotientFilter(Tracer.none(), 3, 4)
    for w in ["cat", "dog", "hen", "owl", "fox"]:
        words.add(w)
    assert fingerprint_of("seal", 7) == fingerprint_of("owl", 7)
    assert words.might_contain("seal")
    assert not words.might_contain("wolf")


# -- SimHash ---------------------------------------------------------------------------


def reference_simhash(document: str, bits: int) -> int:
    """Count the words, then for every bit add the counts of words with a 1 and subtract the rest."""
    counts = Counter(w for w in document.split(" ") if w)
    fingerprint = 0
    for bit in range(bits - 1, -1, -1):
        total = sum(n if (word_hash(w, bits) >> bit) & 1 else -n for w, n in counts.items())
        fingerprint = fingerprint * 2 + (1 if total > 0 else 0)
    return fingerprint


document = st.lists(st.sampled_from(["the", "cat", "sat", "on", "a", "mat", "dog", "ran"]), max_size=8).map(" ".join)


@given(st.integers(2, 16), st.lists(document, min_size=1, max_size=3))
def test_simhash_matches_a_reference(bits, documents):
    simhash = SimHash(Tracer.none(), documents, bits)
    prints = [simhash.fingerprint(d) for d in range(len(documents))]
    for d, text in enumerate(documents):
        assert prints[d] == reference_simhash(text, bits)
    for a in range(len(documents)):
        for b in range(a + 1, len(documents)):
            assert simhash.distance(a, b) == bin(prints[a] ^ prints[b]).count("1")


def test_simhash_near_duplicates_are_close():
    documents = ["the dog ran in the park", "the dog ran in the yard", "please send the invoice"]
    simhash = SimHash(Tracer.none(), documents, 16)
    for d in range(3):
        simhash.fingerprint(d)
    assert simhash.distance(0, 1) <= 2
    assert simhash.distance(0, 2) >= 6
