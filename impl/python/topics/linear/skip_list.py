"""A skip list: a sorted linked list with express lanes, built by tossing coins."""

from algoviz import Prng, TracedNode, Tracer

# The name of the link at each level. Level 0 is the ordinary list; the others are express lanes.
LINKS = ["next", "L1", "L2", "L3"]


class SkipList:
    """Sorted keys in a linked list where some nodes also link far ahead.

    Every node is on level 0. Each node is also on level 1 with probability one half, on
    level 2 with probability one quarter, and so on, decided by coin tosses when it is made.
    """

    def __init__(self, t: Tracer, max_height: int, prng: Prng) -> None:
        self.t = t
        self.max_height = max_height
        self.prng = prng
        self.nodes = t.nodes("list", layout="list")
        # A node before every key, tall enough to start every lane.
        self.head = self.nodes.create(0, label="start")
        self.nodes.pointer("head", self.head)
        self.height = 1  # the number of levels in use

    def predecessors(self, key: int) -> list[TracedNode]:
        """At each level, the last node whose key is less than `key`. Found from the top lane down."""
        before = [self.head] * self.max_height
        cur = self.head
        self.nodes.pointer("cur", cur)
        for level in range(self.height - 1, -1, -1):
            self.t.set("level", level)
            ahead = cur.child(LINKS[level])
            while ahead is not None and ahead.value < key:
                cur = ahead
                self.nodes.pointer("cur", cur)
                ahead = cur.child(LINKS[level])
            before[level] = cur
        return before

    def contains(self, key: int) -> bool:
        before = self.predecessors(key)
        ahead = before[0].next
        self.nodes.drop("cur")
        return ahead is not None and ahead.peek() == key

    def insert(self, key: int) -> bool:
        """Add a key at a height chosen by coin tosses. Returns False if it was already there."""
        before = self.predecessors(key)
        ahead = before[0].next
        if ahead is not None and ahead.peek() == key:
            self.nodes.drop("cur")
            return False
        height = self.toss_height()
        self.t.set("height", height)
        if height > self.height:
            self.height = height  # the lanes above start at the head, which `before` already holds
        node = self.nodes.create(key)
        for level in range(height):
            after = before[level].child(LINKS[level])
            if after is not None:
                node.set_child(LINKS[level], after)
            before[level].set_child(LINKS[level], node)
        self.nodes.drop("cur")
        return True

    def remove(self, key: int) -> bool:
        """Unlink a key from every lane it is on. Returns False if it was not there."""
        before = self.predecessors(key)
        target = before[0].next
        if target is None or target.peek() != key:
            self.nodes.drop("cur")
            return False
        for level in range(self.height):
            if before[level].child(LINKS[level]) is not target:
                break
            before[level].set_child(LINKS[level], target.child(LINKS[level]))
        self.nodes.free(target)
        while self.height > 1 and self.head.child(LINKS[self.height - 1]) is None:
            self.height -= 1
        self.nodes.drop("cur")
        return True

    def toss_height(self) -> int:
        """One level, and one more for each head tossed in a row, up to the limit."""
        height = 1
        while height < self.max_height and self.prng.next_int(2) == 1:
            height += 1
        return height

    def to_list(self) -> list[int]:
        """The keys in increasing order, untraced."""
        keys = []
        node = self.head.next
        while node is not None:
            keys.append(node.peek())
            node = node.next
        return keys


def run(input: dict, t: Tracer) -> None:
    items = SkipList(t, input["max_height"], Prng(input["seed"]))
    for name, key in input["operations"]:
        if name == "insert":
            items.insert(key)
        elif name == "contains":
            items.contains(key)
        elif name == "remove":
            items.remove(key)
