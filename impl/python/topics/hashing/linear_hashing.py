"""Linear hashing: a hash table that grows one bucket at a time. Each overflow splits the
bucket at the split pointer, which sweeps the table in order, whichever bucket overflowed."""

from algoviz import Tracer


class LinearHashTable:
    """A set of non-negative integers in buckets of `capacity` keys, plus overflow chains.

    The table starts with `initial` buckets and may grow to `room`. In round `level` the
    hash is key mod (initial * 2^level); buckets before the split pointer have already been
    split this round, and their keys are placed by the next round's hash instead.
    """

    def __init__(self, t: Tracer, initial: int, capacity: int, room: int) -> None:
        self.t = t
        self.initial = initial
        self.capacity = capacity
        self.level = 0
        self.split = 0  # the next bucket to split
        self.table = t.buckets("table", room)
        t.legend("pivot", "Next to split")
        self.table.mark(0, "pivot")
        self._show()

    def buckets(self) -> int:
        """The number of buckets in use."""
        return (self.initial << self.level) + self.split

    def _show(self) -> None:
        self.t.set("level", self.level)
        self.t.set("split pointer", self.split)
        self.t.set("buckets in use", self.buckets())

    def address(self, key: int) -> int:
        """The key's bucket: by this round's hash, or the next round's if that bucket is already split."""
        size = self.initial << self.level
        bucket = key % size
        if bucket < self.split:
            bucket = key % (2 * size)
            self.t.set("hash", f"{key} mod {size} = {key % size}, already split: {key} mod {2 * size} = {bucket}")
        else:
            self.t.set("hash", f"{key} mod {size} = {bucket}")
        return bucket

    def _find(self, bucket: int, key: int) -> bool:
        self.table.probe(bucket)
        for i in range(self.table.size(bucket)):
            if self.table.key(bucket, i) == key:
                return True
        return False

    def contains(self, key: int) -> bool:
        return self._find(self.address(key), key)

    def add(self, key: int) -> bool:
        """Add a key. Returns False if it was already there. An overflow triggers one split."""
        bucket = self.address(key)
        if self._find(bucket, key):
            return False
        overflow = self.table.size(bucket) >= self.capacity
        self.table.put(bucket, key)
        if overflow:
            self.t.note(f"Bucket {bucket} holds more than {self.capacity} keys: {key} goes on its overflow chain")
            self._split_next()
        return True

    def _split_next(self) -> None:
        """Split the bucket at the split pointer into itself and one new bucket at the end."""
        size = self.initial << self.level
        if size + self.split == self.table.count():
            self.t.note("There is no room for another bucket, so the table does not grow")
            return
        old = self.split
        fresh = old + size
        self.t.note(f"Split bucket {old}, the one at the split pointer: its keys are rehashed mod {2 * size}, into {old} or {fresh}")
        self.table.probe(old)
        i = 0
        while i < self.table.size(old):
            key = self.table.key(old, i)
            if key % (2 * size) == fresh:
                self.table.remove(old, i)
                self.table.put(fresh, key)
            else:
                i += 1
        self.table.mark(old, "idle")
        self.split += 1
        if self.split == size:
            self.level += 1
            self.split = 0
            self.t.note(f"Every bucket of the round is split: the table has {2 * size} buckets and the pointer goes back to 0")
        self.table.mark(self.split, "pivot")
        self._show()

    def to_list(self) -> list[int]:
        """Every key, bucket by bucket, untraced."""
        return [self.table.peek_key(bucket, i) for bucket in range(self.buckets()) for i in range(self.table.size(bucket))]


def run(input: dict, t: Tracer) -> None:
    table = LinearHashTable(t, input["buckets"], input["capacity"], input["room"])
    for name, key in input["operations"]:
        if name == "add":
            table.add(key)
        elif name == "contains":
            table.contains(key)
