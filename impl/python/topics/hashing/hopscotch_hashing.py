"""Hopscotch hashing: open addressing in which every key lies within H buckets of its home.
An insert finds a free bucket further on and hops it back, key by key, into that range."""

from algoviz import Tracer


class HopscotchHashSet:
    """A set of non-negative integers, one key to a bucket, each within `reach` buckets of its home.

    Each bucket also shows its key's distance from home, which is always less than `reach`.
    """

    def __init__(self, t: Tracer, buckets: int, reach: int) -> None:
        self.t = t
        self.reach = reach  # H, the size of a neighbourhood
        self.table = t.buckets("table", buckets)
        self.count = 0

    def home(self, key: int) -> int:
        """The hash function: the first bucket of the key's neighbourhood."""
        return key % self.table.count()

    def _show_home(self, key: int) -> int:
        n = self.table.count()
        home = self.home(key)
        last = (home + self.reach - 1) % n
        self.t.set("hash", f"{key} mod {n} = {home}: neighbourhood {home} to {last}")
        return home

    def find(self, key: int) -> int:
        """The bucket holding the key, or -1. Looks in the key's neighbourhood and nowhere else."""
        home = self._show_home(key)
        for distance in range(self.reach):
            bucket = (home + distance) % self.table.count()
            self.table.probe(bucket)
            if self.table.size(bucket) == 1 and self.table.key(bucket, 0) == key:
                return bucket
        return -1

    def contains(self, key: int) -> bool:
        return self.find(key) != -1

    def add(self, key: int) -> bool:
        """Add a key. Returns False if it was already there or no free bucket can be brought near."""
        if self.find(key) != -1:
            return False
        n = self.table.count()
        if self.count == n:
            self.t.note("The table is full")
            return False
        home = self.home(key)
        # Linear probing for the nearest free bucket, which may lie outside the neighbourhood.
        distance = 0
        free = home
        self.table.probe(free)
        while self.table.size(free) == 1:
            distance += 1
            free = (home + distance) % n
            self.table.probe(free)
        while distance >= self.reach:
            self.t.note(f"Bucket {free} is free but {distance} from home: bring it nearer")
            hop = self._hop_back(free)
            if hop == 0:
                self.t.note(f"No key before bucket {free} may move into it: the table would have to grow")
                return False
            free = (free - hop + n) % n
            distance -= hop
        self.table.put(free, key, distance)
        self.count += 1
        return True

    def _hop_back(self, free: int) -> int:
        """Move a key from one of the H - 1 buckets before `free` into it, the furthest that may go.

        A key may move only if it stays within reach of its own home. Returns how far back the
        free bucket went, or 0 if no key could move.
        """
        n = self.table.count()
        for back in range(self.reach - 1, 0, -1):
            bucket = (free - back + n) % n
            self.table.probe(bucket)
            resident = self.table.key(bucket, 0)
            moved = self.table.value(bucket, 0) + back  # its distance from home after the move
            if moved < self.reach:
                self.t.note(f"Key {resident} moves from bucket {bucket} to {free}, {moved} from its home")
                self.table.remove(bucket, 0)
                self.table.put(free, resident, moved)
                return back
        return 0

    def remove(self, key: int) -> bool:
        """Remove a key. Nothing else moves, and no tombstone is needed."""
        bucket = self.find(key)
        if bucket == -1:
            return False
        self.table.remove(bucket, 0)
        self.count -= 1
        return True

    def to_list(self) -> list[int]:
        """Every key, bucket by bucket, untraced."""
        return [self.table.peek_key(bucket, 0) for bucket in range(self.table.count()) if self.table.size(bucket) == 1]


def run(input: dict, t: Tracer) -> None:
    keys = HopscotchHashSet(t, input["buckets"], input["reach"])
    for name, key in input["operations"]:
        if name == "add":
            keys.add(key)
        elif name == "contains":
            keys.contains(key)
        elif name == "remove":
            keys.remove(key)
