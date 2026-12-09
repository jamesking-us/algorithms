"""Adaptive replacement cache (ARC): a cache of c pages split between T1, pages seen once lately,
and T2, pages seen at least twice. Two ghost lists, B1 and B2, remember the pages recently evicted
from each. A miss that finds its page in a ghost list shows which side was evicted too soon, and
moves the target size p of T1 towards that side."""

from algoviz import TracedNode, Tracer

HIT, GHOST, MISS = 0, 1, 2


class PageList:
    """One of ARC's four lists, least recently used first, drawn as a linked list."""

    def __init__(self, t: Tracer, name: str) -> None:
        self.nodes = t.nodes(name, "list")
        # The first node only carries the list's name; the pages hang off it.
        self.label = self.nodes.create(0, name)
        self.nodes.pointer("head", self.label)
        self.items: list[TracedNode] = []

    def size(self) -> int:
        return len(self.items)

    def find(self, page: int) -> int:
        """Where the page is in the list, or -1. A cache finds it with a hash table, so this is not traced."""
        for i, node in enumerate(self.items):
            if node.peek() == page:
                return i
        return -1

    def push(self, page: int) -> None:
        """Add a page at the most recently used end."""
        node = self.nodes.create(page)
        last = self.items[-1] if self.items else self.label
        last.next = node
        self.items.append(node)

    def remove(self, i: int) -> int:
        """Take out the page at position i (0 is the least recently used) and return it."""
        node = self.items.pop(i)
        page = node.peek()
        before = self.items[i - 1] if i > 0 else self.label
        before.next = node.next
        self.nodes.free(node)
        return page


class Arc:
    def __init__(self, t: Tracer, capacity: int) -> None:
        self.t = t
        self.c = capacity
        self.p = 0  # the target size of T1
        self.t1 = PageList(t, "T1")
        self.t2 = PageList(t, "T2")
        self.b1 = PageList(t, "B1")
        self.b2 = PageList(t, "B2")
        t.set("p", self.p)

    def request(self, page: int) -> int:
        """Serve one reference. Return HIT, GHOST (a miss remembered by a ghost list) or MISS."""
        i = self.t1.find(page)
        if i >= 0:
            self.t1.remove(i)  # seen twice now: it moves to T2
            self.t2.push(page)
            return HIT
        i = self.t2.find(page)
        if i >= 0:
            self.t2.remove(i)
            self.t2.push(page)
            return HIT

        i = self.b1.find(page)
        if i >= 0:
            # Evicted from T1 too soon: T1 should be bigger.
            delta = 1 if self.b1.size() >= self.b2.size() else self.b2.size() // self.b1.size()
            self.p = min(self.c, self.p + delta)
            self.t.set("p", self.p)
            self.replace(False)
            self.b1.remove(i)
            self.t2.push(page)
            return GHOST
        i = self.b2.find(page)
        if i >= 0:
            # Evicted from T2 too soon: T2 should be bigger, so T1 smaller.
            delta = 1 if self.b2.size() >= self.b1.size() else self.b1.size() // self.b2.size()
            self.p = max(0, self.p - delta)
            self.t.set("p", self.p)
            self.replace(True)
            self.b2.remove(i)
            self.t2.push(page)
            return GHOST

        # A page not seen lately. Make room, and keep the ghost lists within their bounds.
        if self.t1.size() + self.b1.size() == self.c:
            if self.t1.size() < self.c:
                self.b1.remove(0)
                self.replace(False)
            else:
                self.t1.remove(0)  # B1 is empty and T1 fills the cache: its oldest page is forgotten
        else:
            total = self.t1.size() + self.t2.size() + self.b1.size() + self.b2.size()
            if total >= self.c:
                if total == 2 * self.c:
                    self.b2.remove(0)
                self.replace(False)
        self.t1.push(page)
        return MISS

    def replace(self, in_b2: bool) -> None:
        """Evict from the cache: from T1 if it is over its target p, otherwise from T2. The page
        is remembered at the recent end of the matching ghost list."""
        size = self.t1.size()
        if size > 0 and (size > self.p or (in_b2 and size == self.p)):
            self.b1.push(self.t1.remove(0))
        else:
            self.b2.push(self.t2.remove(0))


def lru_step(recent: list[int], page: int, capacity: int) -> bool:
    """One reference to a plain LRU cache, least recently used first. Untraced. Return whether it hit."""
    hit = page in recent
    if hit:
        recent.remove(page)
    elif len(recent) == capacity:
        recent.pop(0)
    recent.append(page)
    return hit


def compare(references: list[int], capacity: int, t: Tracer) -> list[int]:
    """Serve the references with ARC and with LRU, side by side. Return the hits of each."""
    table = t.table("hits", ["ARC", "LRU"], [str(page) for page in references])
    chart = t.plot("target", ["p", "T1 size"], "reference", "pages")
    cache = Arc(t, capacity)
    recent: list[int] = []
    hits = [0, 0]
    for now in range(len(references)):
        page = references[now]
        outcome = cache.request(page)
        table.set(0, now, page)
        if outcome == HIT:
            hits[0] += 1
            t.set("ARC hits", hits[0])
            table.mark(0, now, "target")
        else:
            table.mark(0, now, "pivot" if outcome == GHOST else "frontier")
        table.set(1, now, page)
        if lru_step(recent, page, capacity):
            hits[1] += 1
            t.set("LRU hits", hits[1])
            table.mark(1, now, "target")
        else:
            table.mark(1, now, "frontier")
        chart.add("p", now, cache.p)
        chart.add("T1 size", now, cache.t1.size())
    return hits


def run(input: dict, t: Tracer) -> None:
    t.legend("target", "Hit")
    t.legend("frontier", "Miss")
    t.legend("pivot", "Ghost hit")
    compare(input["references"], input["capacity"], t)
