"""An LRU cache: a hash table finds a key at once, and a doubly linked list keeps the keys
in order of use, so the least recently used one can be evicted when the cache is full."""

from algoviz import TracedNode, Tracer


class LruCache:
    """At most `capacity` keys with their values. Keys and values are integers.

    A table entry holds a key, its value and the key's node in the list. The traced table
    shows the first two; the nodes are kept beside it in `node_at`.
    """

    def __init__(self, t: Tracer, capacity: int, buckets: int) -> None:
        self.t = t
        self.capacity = capacity
        self.size = 0
        self.table = t.buckets("table", buckets)
        # node_at[bucket][i] is the node that goes with entry i of the bucket.
        self.node_at: list[list[TracedNode]] = [[] for _ in range(buckets)]
        self.nodes = t.nodes("list", layout="list")
        self.head: TracedNode | None = None  # the most recently used key
        self.tail: TracedNode | None = None  # the least recently used key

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
        """The value cached for a key, or None. A hit makes the key the most recently used."""
        bucket = self._find_bucket(key)
        i = self._position(bucket, key)
        if i == -1:
            self.t.note(f"Miss: {key} is not in the cache")
            return None
        self._move_to_front(self.node_at[bucket][i])
        return self.table.value(bucket, i)

    def put(self, key: int, value: int) -> None:
        """Cache a value for a key, making the key the most recently used."""
        bucket = self._find_bucket(key)
        i = self._position(bucket, key)
        if i != -1:
            self.table.set_value(bucket, i, value)
            self._move_to_front(self.node_at[bucket][i])
            return
        self.table.put(bucket, key, value)
        node = self.nodes.create(key)
        self.node_at[bucket].append(node)
        self._push_front(node)
        self.size += 1
        if self.size > self.capacity:
            self._evict()

    def _push_front(self, node: TracedNode) -> None:
        """Link a new node in before the head."""
        if self.head is None:
            self.tail = node
            self.nodes.pointer("tail", self.tail)
        else:
            node.next = self.head
            self.head.prev = node
        self.head = node
        self.nodes.pointer("head", self.head)

    def _move_to_front(self, node: TracedNode) -> None:
        """Unlink a node from where it is and link it in before the head. Nothing is searched for."""
        if node is self.head:
            return
        before = node.prev
        after = node.next
        before.next = after
        if after is None:
            self.tail = before
            self.nodes.pointer("tail", self.tail)
        else:
            after.prev = before
        node.prev = None
        node.next = self.head
        self.head.prev = node
        self.head = node
        self.nodes.pointer("head", self.head)

    def _evict(self) -> None:
        """Drop the least recently used key: the one in the tail node."""
        self.t.note("One key too many: evict the least recently used, at the tail")
        node = self.tail
        key = node.value
        bucket = self._find_bucket(key)
        i = self._position(bucket, key)
        self.table.remove(bucket, i)
        del self.node_at[bucket][i]
        self.tail = node.prev
        self.nodes.pointer("tail", self.tail)
        if self.tail is None:
            self.head = None
            self.nodes.pointer("head", self.head)
        else:
            self.tail.next = None
        self.nodes.free(node)
        self.size -= 1

    def keys(self) -> list[int]:
        """The keys from most to least recently used, untraced."""
        keys = []
        node = self.head
        while node is not None:
            keys.append(node.peek())
            node = node.next
        return keys

    def items(self) -> list[tuple[int, int]]:
        """Every (key, value) pair in the table, bucket by bucket, untraced."""
        return [
            (self.table.peek_key(bucket, i), self.table.value(bucket, i))
            for bucket in range(self.table.count())
            for i in range(self.table.size(bucket))
        ]


def run(input: dict, t: Tracer) -> None:
    cache = LruCache(t, input["capacity"], input["buckets"])
    for operation in input["operations"]:
        if operation[0] == "get":
            cache.get(operation[1])
        elif operation[0] == "put":
            cache.put(operation[1], operation[2])
