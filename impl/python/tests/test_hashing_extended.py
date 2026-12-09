"""Extendible hashing, linear hashing, hopscotch hashing, the cuckoo filter, MinHash and FKS
perfect hashing, each checked against an independent model."""

import io
import json

from hypothesis import example, given
from hypothesis import strategies as st

from algoviz import Tracer
from topics.hashing import cuckoo_filter as filter_module
from topics.hashing import minhash as minhash_module
from topics.hashing.cuckoo_filter import CuckooFilter
from topics.hashing.extendible_hashing import MAX_DEPTH, ExtendibleHashTable, binary
from topics.hashing.hopscotch_hashing import HopscotchHashSet
from topics.hashing.linear_hashing import LinearHashTable
from topics.hashing.minhash import MinHash, jaccard, percent, shingle_code
from topics.hashing.perfect_hashing import PRIME, PerfectHashSet


def events_of(out: io.StringIO) -> list[dict]:
    """The events written to a tracer's output since it was last emptied."""
    events = [json.loads(line) for line in out.getvalue().splitlines()]
    out.seek(0)
    out.truncate()
    return events


# -- extendible hashing ----------------------------------------------------------------


@given(st.integers(0, 300), st.integers(0, 12))
def test_binary_matches_format(value, width):
    assert binary(value, width) == format(value, "b").zfill(max(width, 1))


def extendible_invariants(table: ExtendibleHashTable) -> None:
    """Every slot points to a used page; a page of local depth d is shared by exactly the
    2^(g - d) slots that agree with it in their last d bits, and holds only keys that agree too."""
    slots = 1 << table.depth
    assert table.directory.count() == slots
    targets = [table.directory.peek_key(slot, 0) for slot in range(slots)]
    for slot in range(slots):
        assert table.directory.size(slot) == 1
        assert table.directory.value(slot, 0) == table.local[targets[slot]]
    for page in range(table.used):
        local = table.local[page]
        assert 0 < local <= table.depth
        mine = [slot for slot in range(slots) if targets[slot] == page]
        assert len(mine) == 1 << (table.depth - local)
        assert len({slot % (1 << local) for slot in mine}) == 1
        assert table.pages.size(page) <= table.capacity
        for i in range(table.pages.size(page)):
            assert targets[table.slot_of(table.pages.peek_key(page, i))] == page
    for page in range(table.used, table.pages.count()):
        assert table.pages.size(page) == 0


@given(
    st.integers(1, 3),
    st.integers(2, 10),
    st.lists(st.tuples(st.sampled_from(["add", "add", "add", "contains"]), st.integers(0, 80)), max_size=50),
)
# Keys that agree in their last four bits cannot be told apart: the fourth doubling is refused.
@example(2, 8, [("add", 0), ("add", 16), ("add", 32), ("contains", 32), ("add", 48), ("contains", 0)])
# One key to a page: every add after the second splits something.
@example(1, 8, [("add", key) for key in range(8)])
def test_extendible_hashing_matches_a_set(capacity, pages, operations):
    out = io.StringIO()
    table = ExtendibleHashTable(Tracer(out), capacity, pages)
    model: set[int] = set()
    for name, key in operations:
        events_of(out)
        if name == "add":
            added = table.add(key)
            if added:
                assert key not in model
                model.add(key)
            elif key not in model:
                # Refused only when the key's page is full and cannot be split.
                page = table.directory.peek_key(table.slot_of(key), 0)
                assert table.pages.size(page) == capacity
                assert table.depth == MAX_DEPTH or table.used == pages
        else:
            assert table.contains(key) == (key in model)
            # A lookup reads one directory slot and one page.
            probes = [e for e in events_of(out) if e["op"] == "buckets.probe"]
            assert [e["id"] for e in probes] == ["directory", "pages"]
        assert sorted(table.to_list()) == sorted(model)
        extendible_invariants(table)


# -- linear hashing --------------------------------------------------------------------


@given(
    st.integers(1, 4),
    st.integers(1, 3),
    st.integers(0, 12),
    st.lists(st.tuples(st.sampled_from(["add", "add", "add", "contains"]), st.integers(0, 99)), max_size=60),
)
@example(2, 2, 2, [("add", 4), ("add", 1), ("add", 3), ("add", 5), ("add", 7), ("contains", 5), ("contains", 3)])
def test_linear_hashing_matches_a_set(initial, capacity, extra_room, operations):
    table = LinearHashTable(Tracer.none(), initial, capacity, initial + extra_room)
    model: set[int] = set()
    overflows = 0
    for name, key in operations:
        if name == "add":
            # The bucket the key belongs in, worked out from the definition: the next round's hash
            # for buckets already split this round.
            size = initial << table.level
            home = key % size if key % size >= table.split else key % (2 * size)
            crowded = table.table.size(home) >= capacity
            assert table.add(key) == (key not in model)
            if key not in model and crowded:
                overflows += 1
            model.add(key)
        else:
            assert table.contains(key) == (key in model)
        assert sorted(table.to_list()) == sorted(model)
        # One split per overflow, until the room runs out.
        assert table.buckets() == min(initial + overflows, initial + extra_room)
        assert 0 <= table.split < initial << table.level
        for bucket in range(table.table.count()):
            for i in range(table.table.size(bucket)):
                assert bucket < table.buckets()
                assert table.address(table.table.peek_key(bucket, i)) == bucket


# -- hopscotch hashing -----------------------------------------------------------------


@given(
    st.integers(1, 12).flatmap(lambda n: st.tuples(st.just(n), st.integers(1, n))),
    st.lists(st.tuples(st.sampled_from(["add", "add", "add", "contains", "remove"]), st.integers(0, 60)), max_size=60),
)
@example((10, 3), [("add", 4), ("add", 14), ("add", 24), ("add", 5), ("add", 34), ("remove", 14), ("add", 34)])
@example((8, 3), [("add", 6), ("add", 7), ("add", 15), ("add", 0), ("add", 14), ("add", 22), ("contains", 7)])
def test_hopscotch_hashing_matches_a_set(shape, operations):
    buckets, reach = shape
    out = io.StringIO()
    keys = HopscotchHashSet(Tracer(out), buckets, reach)
    model: set[int] = set()
    for name, key in operations:
        events_of(out)
        if name == "add":
            added = keys.add(key)
            if key in model:
                assert not added
            elif added:
                model.add(key)
            else:
                # Refused: the table is full or no key could hop back far enough.
                assert keys.to_list() and len(model) <= buckets
        elif name == "contains":
            assert keys.contains(key) == (key in model)
            probes = [e for e in events_of(out) if e["op"] == "buckets.probe"]
            assert len(probes) <= reach  # the neighbourhood and nothing else
        else:
            assert keys.remove(key) == (key in model)
            model.discard(key)
        assert sorted(keys.to_list()) == sorted(model)
        assert keys.count == len(model)
        # Every key is within reach of its home, and its bucket shows how far.
        for bucket in range(buckets):
            if keys.table.size(bucket) == 1:
                key = keys.table.peek_key(bucket, 0)
                distance = (bucket - key % buckets) % buckets
                assert keys.table.value(bucket, 0) == distance < reach


def test_hopscotch_fills_a_table_with_room_to_hop():
    # With the neighbourhood as large as the table, hopscotch is linear probing and never refuses.
    keys = HopscotchHashSet(Tracer.none(), 7, 7)
    for key in [0, 7, 14, 21, 3, 10, 5]:
        assert keys.add(key)
    assert sorted(keys.to_list()) == [0, 3, 5, 7, 10, 14, 21]
    assert not keys.add(28)


# -- cuckoo filter ---------------------------------------------------------------------

WORDS = [a + b for a in "abcxyz" for b in ["", "a", "b", "x"]]  # 24 short words


@given(st.sampled_from([2, 4, 8, 16]), st.integers(0, 15))
def test_cuckoo_filter_other_bucket_is_an_involution(buckets, fingerprint_index):
    words = CuckooFilter(Tracer.none(), buckets, 2, 1)
    fingerprint = fingerprint_index + 1
    for bucket in range(buckets):
        other = words.other_bucket(bucket, fingerprint)
        assert 0 <= other < buckets and other != bucket
        assert words.other_bucket(other, fingerprint) == bucket


@given(
    st.sampled_from([2, 4, 8]),
    st.integers(1, 4),
    st.integers(0, 1000),
    st.lists(st.tuples(st.sampled_from(["add", "add", "query", "remove"]), st.sampled_from(WORDS)), max_size=50),
)
def test_cuckoo_filter_has_no_false_negatives(buckets, slots, seed, operations):
    words = CuckooFilter(Tracer.none(), buckets, slots, seed)
    added: list[str] = []  # the model: a multiset of the words whose fingerprints are stored
    for name, word in operations:
        if name == "add":
            full = words.stash != 0
            assert words.add(word) == (not full)
            if not full:
                added.append(word)
        elif name == "query":
            answer = words.might_contain(word)
            if word in added:
                assert answer  # never "definitely not" for a word that was added
        elif word in added:  # only ever remove words that were added
            assert words.remove(word)
            # Remove a copy of some word with the same fingerprint and the same two buckets.
            twin = next(
                other for other in added
                if words.fingerprint(other) == words.fingerprint(word)
                and {words.first_bucket(other), words.other_bucket(words.first_bucket(other), words.fingerprint(other))}
                == {words.first_bucket(word), words.other_bucket(words.first_bucket(word), words.fingerprint(word))}
            )
            added.remove(twin)
        stored = words.fingerprints()
        assert all(len(bucket) <= slots for bucket in stored)
        assert sum(len(bucket) for bucket in stored) + (1 if words.stash else 0) == len(added)
        # Every stored fingerprint is in one of the two buckets of a word that was added.
        for bucket, fingerprints in enumerate(stored):
            for fingerprint in fingerprints:
                assert any(
                    words.fingerprint(word) == fingerprint
                    and bucket in (words.first_bucket(word), words.other_bucket(words.first_bucket(word), fingerprint))
                    for word in added
                )


def test_cuckoo_filter_false_positive_rate_is_small_when_half_full():
    # 16 buckets of 4 slots, 32 words in: a word never added is wrongly reported about
    # 2 * 4 / 15 of the time at most for these four-bit fingerprints, far from always.
    words = CuckooFilter(Tracer.none(), 16, 4, 7)
    inside = [f"w{n}" for n in range(32)]
    for word in inside:
        assert words.add(word)
    assert all(words.might_contain(word) for word in inside)
    outside = [f"v{n}" for n in range(400)]
    wrong = sum(words.might_contain(word) for word in outside)
    assert 0 < wrong < 400 * 0.4
    assert filter_module.FINGERPRINTS == 15


# -- MinHash ---------------------------------------------------------------------------

TEXTS = st.text(alphabet="ab c", min_size=3, max_size=10)


@given(st.integers(1, 3), st.integers(1, 6), st.lists(TEXTS, min_size=2, max_size=4))
def test_minhash_signatures_are_minimums_over_shingle_sets(width, hashes, documents):
    documents = [d for d in documents if len(d) >= width]
    if len(documents) < 2:
        return
    minhash = MinHash(Tracer.none(), documents, width, hashes)
    for d, document in enumerate(documents):
        minhash.sign(d)
        shingles = {document[i : i + width] for i in range(len(document) - width + 1)}
        expected = [min(minhash_module.hash_value(row, shingle_code(s)) for s in shingles) for row in range(hashes)]
        assert minhash.signature(d) == expected
    for first in range(len(documents)):
        for second in range(first + 1, len(documents)):
            a = {documents[first][i : i + width] for i in range(len(documents[first]) - width + 1)}
            b = {documents[second][i : i + width] for i in range(len(documents[second]) - width + 1)}
            assert jaccard(documents[first], documents[second], width) == (len(a & b), len(a | b))
            agree = minhash.compare(first, second)
            assert agree == sum(x == y for x, y in zip(minhash.signature(first), minhash.signature(second)))
            if a == b:
                assert agree == hashes  # the same shingles give the same signature


@given(st.integers(0, 50), st.integers(1, 50))
def test_percent_rounds_half_up(numerator, denominator):
    from fractions import Fraction

    exact = Fraction(100 * numerator, denominator)
    assert percent(numerator, denominator) == int(exact + Fraction(1, 2))


def test_shingle_codes_are_distinct():
    alphabet = "abc d"
    codes = {shingle_code(a + b + c) for a in alphabet for b in alphabet for c in alphabet}
    assert len(codes) == len(alphabet) ** 3


def test_minhash_estimate_tracks_jaccard_with_many_hash_functions():
    # With 200 hash functions the share of agreeing rows is close to the true similarity.
    first, second = "the quick brown fox jumps", "the quick brown dog jumps"
    minhash = MinHash(Tracer.none(), [first, second], 3, 200)
    minhash.sign(0)
    minhash.sign(1)
    shared, together = jaccard(first, second, 3)
    agree = minhash.compare(0, 1)
    assert abs(agree / 200 - shared / together) < 0.15


# -- perfect hashing -------------------------------------------------------------------


@given(st.sets(st.integers(0, PRIME - 1), min_size=1, max_size=20), st.integers(0, 10**6))
@example({10, 20, 30, 40, 50, 60}, 4)
def test_perfect_hashing_finds_exactly_its_keys(keys, seed):
    keys = sorted(keys)
    out = io.StringIO()
    table = PerfectHashSet(Tracer(out), keys, seed)
    n = len(keys)
    assert sorted(table.to_list()) == keys
    assert table.slots() <= 4 * n
    # Each bucket's table has b^2 slots and its keys sit where its own hash sends them.
    for j in range(n):
        assert table.sizes[j] == table.first.size(j) ** 2
        a = table.params.value(j, 2)
        b = table.params.value(j, 3)
        for i in range(table.first.size(j)):
            key = table.first.peek_key(j, i)
            slot = table.starts[j] + ((a * key + b) % PRIME) % table.sizes[j]
            assert table.second.peek_key(slot, 0) == key
    for key in range(PRIME):
        events_of(out)
        assert table.contains(key) == (key in keys)
        # Never more than one slot of the second level is looked at.
        probes = [e for e in events_of(out) if e["op"] == "buckets.probe"]
        assert len(probes) <= 1
