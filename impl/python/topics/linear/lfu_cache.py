"""An LFU cache: when it is full, it evicts the key that has been used least often, and among
those the one that has gone longest without being used. Every operation takes constant time."""

from algoviz import TracedNode, Tracer


class LfuCache:
    """At most `capacity` keys with their values, for a capacity of at least 1. Keys and values are integers.

    A table entry holds a key, its value, how often the key has been used, and the key's node.
    The traced table shows the first two; the others are kept beside it in `uses_at` and `node_at`.

    For every number of uses there is a doubly linked list of the keys used that often, from
    the least to the most recently used. Each list starts with a header node that holds no
    key, so that linking and unlinking never meet an empty list: `newer` links lead from the
    header down the list and `parent` links lead back.
    """

    def __init__(self, t: Tracer, capacity: int, buckets: int) -> None:
        self.t = t
        self.capacity = capacity
        self.size = 0
        self.table = t.buckets("table", buckets)
        # uses_at[bucket][i] and node_at[bucket][i] go with entry i of the bucket.
        self.uses_at: list[list[int]] = [[] for _ in range(buckets)]
        self.node_at: list[list[TracedNode]] = [[] for _ in range(buckets)]
        self.nodes = t.nodes("lists", layout="tree")
        self.headers: list[TracedNode] = []  # headers[u - 1] starts the list of the keys used u times
        self.last: list[TracedNode] = []  # last[u - 1] ends that list: its header, while the list is empty
        self.least = 0  # the smallest number of uses of any key in the cache
        self._add_list()

    def _add_list(self) -> None:
        """Start the list for one more use than the longest-used key has had so far."""
        uses = len(self.headers) + 1
        header = self.nodes.create(uses, label=f"×{uses}")
        self.headers.append(header)
        self.last.append(header)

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

    def get(self, key: int) -> int | None:
        """The value cached for a key, or None. A hit counts as one more use of the key."""
        bucket = self._find_bucket(key)
        i = self._position(bucket, key)
        if i == -1:
            self.t.note(f"Miss: {key} is not in the cache")
            return None
        self._use(bucket, i)
        return self.table.value(bucket, i)

    def put(self, key: int, value: int) -> None:
        """Cache a value for a key. Changing the value of a cached key counts as a use of it."""
        bucket = self._find_bucket(key)
        i = self._position(bucket, key)
        if i != -1:
            self.table.set_value(bucket, i, value)
            self._use(bucket, i)
            return
        if self.size == self.capacity:
            self._evict()  # before the new key goes in: with its single use, it would be the victim itself
        self.table.put(bucket, key, value)
        node = self.nodes.create(key)
        self.uses_at[bucket].append(1)
        self.node_at[bucket].append(node)
        self._append(node, 1)
        self._set_least(1)
        self.size += 1

    def _use(self, bucket: int, i: int) -> None:
        """Count one more use of an entry: move its node to the end of the next list."""
        node = self.node_at[bucket][i]
        uses = self.uses_at[bucket][i]
        before = node.parent
        after = node.child("newer")
        if uses == len(self.headers):
            self._add_list()
        self._append(node, uses + 1)  # join the next list first, then close the gap in the old one
        self._close_gap(before, after, uses)
        if after is not None:
            node.set_child("newer", None)
        self.uses_at[bucket][i] = uses + 1
        if uses == self.least and self.last[uses - 1] is self.headers[uses - 1]:
            self._set_least(uses + 1)  # that was the last of the least used keys

    def _set_least(self, uses: int) -> None:
        """Remember the smallest number of uses of any key."""
        if uses != self.least:
            self.least = uses
            self.t.set("least uses", uses)

    def _append(self, node: TracedNode, uses: int) -> None:
        """Link a node in at the end of the list for `uses`: it is the most recently used key there."""
        last = self.last[uses - 1]
        last.set_child("newer", node)
        node.parent = last
        self.last[uses - 1] = node

    def _close_gap(self, before: TracedNode, after: TracedNode | None, uses: int) -> None:
        """Join the two neighbours of a node that leaves the list for `uses`. Nothing is searched for."""
        before.set_child("newer", after)
        if after is None:
            self.last[uses - 1] = before
        else:
            after.parent = before

    def _evict(self) -> None:
        """Drop the first key of the list for the smallest number of uses."""
        self.t.note("The cache is full: of the keys used least often, evict the least recently used")
        node = self.headers[self.least - 1].child("newer")
        node.mark("rejected")
        key = node.value
        bucket = self._find_bucket(key)
        i = self._position(bucket, key)
        self.table.remove(bucket, i)
        del self.uses_at[bucket][i]
        del self.node_at[bucket][i]
        self._close_gap(self.headers[self.least - 1], node.child("newer"), self.least)
        self.nodes.free(node)
        self.size -= 1

    def keys_by_use(self) -> list[list[int]]:
        """For each number of uses from 1 up, its keys from least to most recently used. Untraced."""
        lists = []
        for header in self.headers:
            keys = []
            node = header.child("newer")
            while node is not None:
                keys.append(node.peek())
                node = node.child("newer")
            lists.append(keys)
        return lists

    def items(self) -> list[tuple[int, int]]:
        """Every (key, value) pair in the table, bucket by bucket, untraced."""
        return [
            (self.table.peek_key(bucket, i), self.table.value(bucket, i))
            for bucket in range(self.table.count())
            for i in range(self.table.size(bucket))
        ]


def run(input: dict, t: Tracer) -> None:
    cache = LfuCache(t, input["capacity"], input["buckets"])
    for operation in input["operations"]:
        if operation[0] == "get":
            cache.get(operation[1])
        elif operation[0] == "put":
            cache.put(operation[1], operation[2])
