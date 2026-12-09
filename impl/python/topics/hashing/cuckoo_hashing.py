"""Cuckoo hashing: two tables and two hash functions. Every key is in one of its two homes,
so a lookup reads at most two buckets; an insert makes room by pushing a key to its other home."""

from algoviz import Tracer


class CuckooHashSet:
    """A set of non-negative integers in two tables of the same size, one key to a bucket."""

    MAX_MOVES = 6  # placements one insert may make before the tables are rebuilt

    def __init__(self, t: Tracer, buckets: int) -> None:
        self.t = t
        self.tables = [t.buckets("first table", buckets), t.buckets("second table", buckets)]
        self.count = 0

    def buckets(self) -> int:
        """The number of buckets in each table."""
        return self.tables[0].count()

    def home(self, which: int, key: int) -> int:
        """The two hash functions: a key's home in the first table (0) and in the second (1)."""
        if which == 0:
            return key % self.buckets()
        return (key // self.buckets()) % self.buckets()

    def _show_homes(self, key: int) -> None:
        """Put both hash values of a key in the variables panel."""
        n = self.buckets()
        self.t.set("h1", f"{key} mod {n} = {self.home(0, key)}")
        self.t.set("h2", f"({key} div {n}) mod {n} = {self.home(1, key)}")

    def _find(self, key: int) -> int:
        """Which table holds the key, or -1. Reads the key's two homes and nothing else."""
        self._show_homes(key)
        for which in range(2):
            bucket = self.home(which, key)
            self.tables[which].probe(bucket)
            if self.tables[which].size(bucket) == 1 and self.tables[which].key(bucket, 0) == key:
                return which
        return -1

    def contains(self, key: int) -> bool:
        return self._find(key) != -1

    def add(self, key: int) -> bool:
        """Add a key. Returns False if it was already there."""
        if self._find(key) != -1:
            return False
        homeless = self._place(key)
        if homeless != -1:
            self._rebuild(homeless)
        self.count += 1
        return True

    def _place(self, key: int) -> int:
        """Put a key in its home in the first table, pushing out whatever is there.

        The key pushed out goes to its home in the other table, and so on. Returns -1 once a
        key lands in an empty bucket, or the key left without a bucket after MAX_MOVES placements.
        """
        carried = key
        which = 0
        for _ in range(self.MAX_MOVES):
            table = self.tables[which]
            bucket = self.home(which, carried)
            table.probe(bucket)
            if table.size(bucket) == 0:
                table.put(bucket, carried)
                return -1
            evicted = table.key(bucket, 0)
            table.remove(bucket, 0)
            table.put(bucket, carried)
            carried = evicted
            which = 1 - which
            name = "first" if which == 0 else "second"
            self.t.note(f"{carried} is pushed out and goes to its home in the {name} table")
            self._show_homes(carried)
        return carried

    def _rebuild(self, homeless: int) -> None:
        """Double both tables and place every key again, until every key has a bucket."""
        keys = self.to_list() + [homeless]
        while True:
            self.t.note(
                f"{self.MAX_MOVES} placements and {homeless} still has no bucket: "
                f"grow both tables to {2 * self.buckets()} buckets and place every key again"
            )
            size = 2 * self.buckets()
            self.tables[0].resize(size)
            self.tables[1].resize(size)
            homeless = -1
            for key in keys:
                self._show_homes(key)
                homeless = self._place(key)
                if homeless != -1:
                    break
            if homeless == -1:
                return

    def remove(self, key: int) -> bool:
        """Remove a key. Returns False if it was not there."""
        which = self._find(key)
        if which == -1:
            return False
        self.tables[which].remove(self.home(which, key), 0)
        self.count -= 1
        return True

    def to_list(self) -> list[int]:
        """Every key: the first table bucket by bucket, then the second. Untraced."""
        return [
            table.peek_key(bucket, 0)
            for table in self.tables
            for bucket in range(table.count())
            if table.size(bucket) == 1
        ]


def run(input: dict, t: Tracer) -> None:
    keys = CuckooHashSet(t, input["buckets"])
    for name, key in input["operations"]:
        if name == "add":
            keys.add(key)
        elif name == "contains":
            keys.contains(key)
        elif name == "remove":
            keys.remove(key)
