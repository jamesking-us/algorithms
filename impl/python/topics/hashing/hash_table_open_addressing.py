"""A hash table with open addressing: every key lives in the bucket array itself, and a
collision is resolved by trying the next bucket (linear probing)."""

from algoviz import Tracer


class LinearProbingHashSet:
    """A set of non-negative integers."""

    MAX_LOAD = 0.5  # grow when more than half the buckets hold a key or a tombstone

    def __init__(self, t: Tracer, buckets: int) -> None:
        self.t = t
        self.table = t.buckets("table", buckets)
        self.tombstone = [False] * buckets  # buckets a key was removed from
        self.count = 0  # keys
        self.used = 0  # keys and tombstones

    def bucket_of(self, key: int) -> int:
        """The hash function: the bucket a key is tried in first, its home."""
        return key % self.table.count()

    def _search(self, key: int) -> tuple[int, int]:
        """Probe bucket after bucket from the key's home.

        Returns the bucket holding the key (or -1), and the bucket a new key should go in:
        the first tombstone passed, otherwise the empty bucket that ended the search.
        """
        bucket = self.bucket_of(key)
        self.t.set("hash", f"{key} mod {self.table.count()} = {bucket}")
        free = -1
        while True:
            self.table.probe(bucket)
            if self.table.size(bucket) == 1:
                if self.table.key(bucket, 0) == key:
                    return bucket, free
            elif self.tombstone[bucket]:
                self.t.note("A tombstone: a key was removed here, so the search goes on")
                if free == -1:
                    free = bucket
            else:
                return -1, free if free != -1 else bucket  # an empty bucket ends the search
            bucket = (bucket + 1) % self.table.count()

    def contains(self, key: int) -> bool:
        found, _ = self._search(key)
        return found != -1

    def add(self, key: int) -> bool:
        """Add a key. Returns False if it was already there."""
        found, free = self._search(key)
        if found != -1:
            return False
        if self.tombstone[free]:
            self.tombstone[free] = False
            self.table.mark(free, "idle")  # reuse the tombstone
        else:
            self.used += 1
        self.table.put(free, key)
        self.count += 1
        if self.used > self.MAX_LOAD * self.table.count():
            self._grow()
        return True

    def remove(self, key: int) -> bool:
        """Remove a key, leaving a tombstone. Returns False if it was not there."""
        found, _ = self._search(key)
        if found == -1:
            return False
        self.table.remove(found, 0)
        self.table.mark(found, "rejected")
        self.tombstone[found] = True
        self.count -= 1
        return True

    def _grow(self) -> None:
        """Double the number of buckets and put every key back. Tombstones are not kept."""
        keys = self.to_list()
        self.t.note("More than half used: double the buckets and rehash every key")
        self.table.resize(2 * self.table.count())
        self.tombstone = [False] * self.table.count()
        self.used = len(keys)
        for key in keys:
            bucket = self.bucket_of(key)
            while self.table.size(bucket) == 1:
                bucket = (bucket + 1) % self.table.count()
            self.table.put(bucket, key)

    def to_list(self) -> list[int]:
        """Every key, bucket by bucket, untraced."""
        return [
            self.table.peek_key(bucket, 0)
            for bucket in range(self.table.count())
            if self.table.size(bucket) == 1
        ]


def run(input: dict, t: Tracer) -> None:
    keys = LinearProbingHashSet(t, input["buckets"])
    for name, key in input["operations"]:
        if name == "add":
            keys.add(key)
        elif name == "contains":
            keys.contains(key)
        elif name == "remove":
            keys.remove(key)
