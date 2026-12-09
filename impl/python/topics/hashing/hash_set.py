"""What a hash set is for: asking "have I seen this value before?" without searching a list."""

from algoviz import TracedArray, TracedList, Tracer


class IntHashSet:
    """A set of non-negative integers: a hash table with separate chaining."""

    def __init__(self, t: Tracer, buckets: int) -> None:
        self.t = t
        self.table = t.buckets("set", buckets)
        self.count = 0

    def _find_bucket(self, key: int) -> int:
        """Hash the key and go to its bucket."""
        bucket = key % self.table.count()
        self.t.set("hash", f"{key} mod {self.table.count()} = {bucket}")
        self.table.probe(bucket)
        return bucket

    def _position(self, bucket: int, key: int) -> int:
        """Where the key is in the bucket's chain, or -1."""
        for i in range(self.table.size(bucket)):
            if self.table.key(bucket, i) == key:
                return i
        return -1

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

    def to_list(self) -> list[int]:
        """Every key, bucket by bucket, untraced."""
        return [
            self.table.peek_key(bucket, i)
            for bucket in range(self.table.count())
            for i in range(self.table.size(bucket))
        ]


def unique(a: TracedArray, seen: IntHashSet, result: TracedList) -> None:
    """Copy the values of `a` to `result`, keeping only the first occurrence of each."""
    for i in range(a.size()):
        a.pointer("i", i)
        value = a.get(i)
        if seen.add(value):
            result.append(value)
            a.mark(i, "path")
        else:
            a.mark(i, "rejected")  # seen before
    a.pointer("i", -1)


def intersection(a: TracedArray, b: TracedArray, seen: IntHashSet, result: TracedList) -> None:
    """Put the values found in both `a` and `b` in `result`, each one once, in the order of `b`."""
    for i in range(a.size()):
        a.pointer("i", i)
        value = a.get(i)
        seen.add(value)
    a.pointer("i", -1)
    for j in range(b.size()):
        b.pointer("j", j)
        value = b.get(j)
        if seen.remove(value):  # taken out, so a repeat in b is not reported again
            result.append(value)
            b.mark(j, "path")
        else:
            b.mark(j, "rejected")
    b.pointer("j", -1)


def run(input: dict, t: Tracer) -> None:
    a = t.array("a", input["a"])
    if input["task"] == "unique":
        seen = IntHashSet(t, input["buckets"])
        unique(a, seen, t.list("result"))
    elif input["task"] == "intersection":
        b = t.array("b", input["b"])
        seen = IntHashSet(t, input["buckets"])
        intersection(a, b, seen, t.list("result"))
