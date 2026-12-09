"""Robin Hood hashing: open addressing where a key far from its home takes the bucket of a
key that is closer to its own, so that no key ends up much further away than the rest."""

from algoviz import Tracer


class RobinHoodHashSet:
    """A set of non-negative integers in a fixed number of buckets.

    Each bucket holds at most one key, and with it the key's distance from its home
    bucket: how many buckets past the one its hash names it had to go.
    """

    def __init__(self, t: Tracer, buckets: int) -> None:
        self.t = t
        self.table = t.buckets("table", buckets)
        self.count = 0

    def home(self, key: int) -> int:
        """The hash function: the bucket a key is tried in first."""
        return key % self.table.count()

    def find(self, key: int) -> int:
        """The bucket holding the key, or -1. Stops as soon as the key could not be further on."""
        bucket = self.home(key)
        self.t.set("hash", f"{key} mod {self.table.count()} = {bucket}")
        distance = 0
        while distance < self.table.count():
            self.table.probe(bucket)
            if self.table.size(bucket) == 0:
                return -1
            if self.table.key(bucket, 0) == key:
                return bucket
            if self.table.value(bucket, 0) < distance:
                self.t.note(
                    f"{self.table.peek_key(bucket, 0)} is nearer its home than {key} would be here, "
                    f"so {key} cannot be further on"
                )
                return -1
            bucket = (bucket + 1) % self.table.count()
            distance += 1
        return -1

    def contains(self, key: int) -> bool:
        return self.find(key) != -1

    def add(self, key: int) -> bool:
        """Add a key. Returns False if it was already there or the table is full."""
        if self.count == self.table.count():
            self.t.note("The table is full")
            return False
        bucket = self.home(key)
        self.t.set("hash", f"{key} mod {self.table.count()} = {bucket}")
        carried = key
        distance = 0
        while True:
            self.table.probe(bucket)
            if self.table.size(bucket) == 0:
                self.table.put(bucket, carried, distance)
                self.count += 1
                return True
            resident = self.table.key(bucket, 0)
            if resident == carried:
                return False
            resident_distance = self.table.value(bucket, 0)
            if resident_distance < distance:
                # Take from the rich and give to the poor: the key further from home gets the bucket.
                self.t.note(
                    f"{resident} is {resident_distance} from home and {carried} is {distance}: "
                    f"{carried} takes the bucket and {resident} moves on"
                )
                self.table.remove(bucket, 0)
                self.table.put(bucket, carried, distance)
                carried = resident
                distance = resident_distance
            bucket = (bucket + 1) % self.table.count()
            distance += 1

    def remove(self, key: int) -> bool:
        """Remove a key and close the gap by moving the keys after it one bucket back."""
        bucket = self.find(key)
        if bucket == -1:
            return False
        self.table.remove(bucket, 0)
        self.count -= 1
        following = (bucket + 1) % self.table.count()
        while self.table.size(following) == 1 and self.table.value(following, 0) > 0:
            moved = self.table.peek_key(following, 0)
            distance = self.table.value(following, 0)
            self.table.remove(following, 0)
            self.table.put(bucket, moved, distance - 1)
            bucket = following
            following = (bucket + 1) % self.table.count()
        return True

    def to_list(self) -> list[int]:
        """Every key, bucket by bucket, untraced."""
        return [
            self.table.peek_key(bucket, 0)
            for bucket in range(self.table.count())
            if self.table.size(bucket) == 1
        ]

    def distances(self) -> list[int]:
        """Each key's distance from home, bucket by bucket, untraced."""
        return [
            self.table.value(bucket, 0)
            for bucket in range(self.table.count())
            if self.table.size(bucket) == 1
        ]


def run(input: dict, t: Tracer) -> None:
    keys = RobinHoodHashSet(t, input["buckets"])
    for name, key in input["operations"]:
        if name == "add":
            keys.add(key)
        elif name == "contains":
            keys.contains(key)
        elif name == "remove":
            keys.remove(key)
