"""A cuckoo filter: a few bits per word answer "was this word added?" with "definitely not"
or "probably yes". It keeps a short fingerprint of each word in one of two buckets, and unlike
a Bloom filter it can remove a word again."""

from algoviz import Prng, Tracer

FINGERPRINTS = 15  # fingerprints run from 1 to 15: four bits, with 0 kept for "empty"
MAX_KICKS = 8  # fingerprints one insert may push out before the filter counts as full


def hash_of(word: str, multiplier: int) -> int:
    """A number computed from every letter of the word. Each multiplier gives a different function."""
    h = 0
    for letter in word:
        h = (h * multiplier + ord(letter)) & 0x7FFFFFFF  # keep 31 bits: the same in every language
    return h


def fingerprint_hash(fingerprint: int) -> int:
    """A hash of the fingerprint alone, so that either bucket can be found from the other."""
    return (fingerprint * 2654435761) % 4294967296 // 65536


class CuckooFilter:
    """A multiset of words stored as fingerprints in buckets of `slots` entries each.

    The number of buckets must be a power of two, at least 2, so that `i xor offset(f)` always
    names another bucket and applying it twice leads back to `i`.
    """

    def __init__(self, t: Tracer, buckets: int, slots: int, seed: int) -> None:
        self.t = t
        self.slots = slots
        self.prng = Prng(seed)
        self.table = t.buckets("filter", buckets)
        self.stash = 0  # a fingerprint with no bucket after a failed insert; 0 when there is none
        self.stash_bucket = 0

    def fingerprint(self, word: str) -> int:
        return hash_of(word, 37) % FINGERPRINTS + 1

    def first_bucket(self, word: str) -> int:
        return hash_of(word, 31) % self.table.count()

    def offset(self, fingerprint: int) -> int:
        """What to xor a bucket number with to reach the other bucket: from 1 to buckets - 1, never 0."""
        return 1 + fingerprint_hash(fingerprint) % (self.table.count() - 1)

    def other_bucket(self, bucket: int, fingerprint: int) -> int:
        """The fingerprint's other bucket, worked out from this one and the fingerprint alone."""
        return bucket ^ self.offset(fingerprint)

    def _locate(self, word: str) -> tuple[int, int, int]:
        """The word's fingerprint and its two buckets, shown in the variables panel."""
        fingerprint = self.fingerprint(word)
        first = self.first_bucket(word)
        second = self.other_bucket(first, fingerprint)
        self.t.set("fingerprint", f"{word}: {fingerprint}")
        self.t.set("buckets", f"i1 = {first}, i2 = {first} xor {self.offset(fingerprint)} = {second}")
        return fingerprint, first, second

    def _find(self, bucket: int, fingerprint: int) -> int:
        """Where the fingerprint is in the bucket, or -1."""
        self.table.probe(bucket)
        for i in range(self.table.size(bucket)):
            if self.table.key(bucket, i) == fingerprint:
                return i
        return -1

    def add(self, word: str) -> bool:
        """Store the word's fingerprint. Returns False if the filter is already full."""
        if self.stash != 0:
            self.t.note("The filter is full: a fingerprint is already waiting in the stash")
            return False
        fingerprint, first, second = self._locate(word)
        for bucket in (first, second):
            self.table.probe(bucket)
            if self.table.size(bucket) < self.slots:
                self.table.put(bucket, fingerprint)
                return True
        # Both buckets are full: push a fingerprint out and send it to its other bucket.
        bucket = first if self.prng.next_int(2) == 0 else second
        for _ in range(MAX_KICKS):
            victim_slot = self.prng.next_int(self.slots)
            victim = self.table.key(bucket, victim_slot)
            self.table.remove(bucket, victim_slot)
            self.table.put(bucket, fingerprint)
            fingerprint = victim
            bucket = self.other_bucket(bucket, fingerprint)
            self.t.note(f"Fingerprint {fingerprint} is pushed out and goes to its other bucket, {bucket}")
            self.table.probe(bucket)
            if self.table.size(bucket) < self.slots:
                self.table.put(bucket, fingerprint)
                return True
        self.t.note(f"{MAX_KICKS} fingerprints moved and {fingerprint} still has no room: keep it in the stash")
        self.stash = fingerprint
        self.stash_bucket = bucket
        self.t.set("stash", f"{fingerprint} (bucket {bucket})")
        return True

    def _in_stash(self, fingerprint: int, first: int, second: int) -> bool:
        return self.stash == fingerprint and (self.stash_bucket == first or self.stash_bucket == second)

    def might_contain(self, word: str) -> bool:
        """False means the word was never added. True means it probably was."""
        fingerprint, first, second = self._locate(word)
        if self._find(first, fingerprint) != -1 or self._find(second, fingerprint) != -1:
            self.t.note(f"{word}: probably added, because fingerprint {fingerprint} is in one of its buckets")
            return True
        if self._in_stash(fingerprint, first, second):
            self.t.note(f"{word}: probably added, because fingerprint {fingerprint} is in the stash")
            return True
        self.t.note(f"{word}: definitely not added, because neither bucket holds fingerprint {fingerprint}")
        return False

    def remove(self, word: str) -> bool:
        """Remove one copy of the word's fingerprint. Only remove words that were added."""
        fingerprint, first, second = self._locate(word)
        for bucket in (first, second):
            i = self._find(bucket, fingerprint)
            if i != -1:
                self.table.remove(bucket, i)
                return True
        if self._in_stash(fingerprint, first, second):
            self.stash = 0
            self.t.set("stash", None)
            return True
        return False

    def fingerprints(self) -> list[list[int]]:
        """The fingerprints in each bucket, untraced."""
        return [[self.table.peek_key(b, i) for i in range(self.table.size(b))] for b in range(self.table.count())]


def run(input: dict, t: Tracer) -> None:
    words = CuckooFilter(t, input["buckets"], input["slots"], input["seed"])
    for name, word in input["operations"]:
        if name == "add":
            words.add(word)
        elif name == "query":
            words.might_contain(word)
        elif name == "remove":
            words.remove(word)
