"""Double hashing: open addressing in which a second hash function chooses each key's step,
so keys that collide in their first bucket go on to different buckets."""

from algoviz import Tracer


class DoubleHashingSet:
    """A set of non-negative integers in a table whose number of buckets is prime.

    Key k is tried in buckets h1, h1 + h2, h1 + 2*h2, ... (mod m), with h1 = k mod m and
    h2 = 1 + k mod (m - 1). The step h2 is never 0 and, m being prime, shares no factor with
    m, so the sequence visits every bucket before it repeats.
    """

    def __init__(self, t: Tracer, buckets: int) -> None:
        self.t = t
        self.table = t.buckets("table", buckets)
        self.tombstone = [False] * buckets  # buckets a key was removed from
        self.count = 0

    def home(self, key: int) -> int:
        """The first hash: the bucket a key is tried in first."""
        return key % self.table.count()

    def step(self, key: int) -> int:
        """The second hash: how far apart the buckets a key tries are. From 1 to m - 1."""
        return 1 + key % (self.table.count() - 1)

    def _search(self, key: int) -> tuple[int, int]:
        """Probe the key's sequence of buckets.

        Returns the bucket holding the key (or -1), and the bucket a new key should go in: the
        first tombstone passed, otherwise the empty bucket that ended the search; -1 if there is
        neither.
        """
        m = self.table.count()
        home = self.home(key)
        step = self.step(key)
        self.t.set("h1", f"{key} mod {m} = {home}")
        self.t.set("h2", f"1 + {key} mod {m - 1} = {step}")
        bucket = home
        free = -1
        sequence = []
        for i in range(m):
            self.table.probe(bucket)
            sequence.append(str(bucket))
            self.t.set("probe", f"({home} + {i} × {step}) mod {m} = {bucket}")
            self.t.set("sequence", ", ".join(sequence))
            if self.table.size(bucket) == 1:
                if self.table.key(bucket, 0) == key:
                    return bucket, free
            elif self.tombstone[bucket]:
                self.t.note("A tombstone: a key was removed here, so the search goes on")
                if free == -1:
                    free = bucket
            else:
                return -1, free if free != -1 else bucket  # an empty bucket ends the search
            bucket = (bucket + step) % m
        self.t.note(f"All {m} buckets probed: there is no empty bucket to stop at")
        return -1, free

    def contains(self, key: int) -> bool:
        found, _ = self._search(key)
        return found != -1

    def add(self, key: int) -> bool:
        """Add a key. Returns False if it was already there or the table is full."""
        found, free = self._search(key)
        if found != -1:
            return False
        if free == -1:
            self.t.note(f"No bucket is free: {key} cannot be added")
            return False
        if self.tombstone[free]:
            self.tombstone[free] = False
            self.table.mark(free, "idle")  # reuse the tombstone
        self.table.put(free, key)
        self.count += 1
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

    def to_list(self) -> list[int]:
        """Every key, bucket by bucket, untraced."""
        return [
            self.table.peek_key(bucket, 0)
            for bucket in range(self.table.count())
            if self.table.size(bucket) == 1
        ]


def run(input: dict, t: Tracer) -> None:
    keys = DoubleHashingSet(t, input["buckets"])
    t.legend("rejected", "Tombstone")
    for name, key in input["operations"]:
        if name == "add":
            keys.add(key)
        elif name == "contains":
            keys.contains(key)
        elif name == "remove":
            keys.remove(key)
