"""A hash table with separate chaining: each bucket holds a list of the keys that hash to it."""

from algoviz import Tracer


class ChainedHashSet:
    """A set of non-negative integers."""

    MAX_LOAD = 1.0  # grow when there are more keys than buckets

    def __init__(self, t: Tracer, buckets: int) -> None:
        self.t = t
        self.table = t.buckets("table", buckets)
        self.count = 0

    def bucket_of(self, key: int) -> int:
        """The hash function: which bucket a key belongs in."""
        return key % self.table.count()

    def _position(self, bucket: int, key: int) -> int:
        """Where the key is in the bucket's chain, or -1. Compares one entry at a time."""
        for i in range(self.table.size(bucket)):
            if self.table.key(bucket, i) == key:
                return i
        return -1

    def _find_bucket(self, key: int) -> int:
        """Hash the key and go to its bucket."""
        bucket = self.bucket_of(key)
        self.t.set("hash", f"{key} mod {self.table.count()} = {bucket}")
        self.table.probe(bucket)
        return bucket

    def contains(self, key: int) -> bool:
        bucket = self._find_bucket(key)
        return self._position(bucket, key) != -1

    def add(self, key: int) -> bool:
        """Add a key. Returns False if it was already there."""
        bucket = self._find_bucket(key)
        if self._position(bucket, key) != -1:
            return False
        self.table.put(bucket, key)
        self.count += 1
        if self.count > self.MAX_LOAD * self.table.count():
            self._grow()
        return True

    def remove(self, key: int) -> bool:
        """Remove a key. Returns False if it was not there."""
        bucket = self._find_bucket(key)
        i = self._position(bucket, key)
        if i == -1:
            return False
        self.table.remove(bucket, i)
        self.count -= 1
        return True

    def _grow(self) -> None:
        """Double the number of buckets and put every key in its new bucket."""
        keys = self.to_list()
        self.t.note("Too full: double the buckets and rehash every key")
        self.table.resize(2 * self.table.count())
        for key in keys:
            self.table.put(self.bucket_of(key), key)

    def to_list(self) -> list[int]:
        """Every key, bucket by bucket, untraced."""
        return [
            self.table.peek_key(bucket, i)
            for bucket in range(self.table.count())
            for i in range(self.table.size(bucket))
        ]


def run(input: dict, t: Tracer) -> None:
    keys = ChainedHashSet(t, input["buckets"])
    for name, key in input["operations"]:
        if name == "add":
            keys.add(key)
        elif name == "contains":
            keys.contains(key)
        elif name == "remove":
            keys.remove(key)
