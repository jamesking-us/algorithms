"""Heavy hitters: find the items that make up a large share of a stream with k counters, whatever
the number of different items. Misra-Gries decrements every counter when a new item finds none
free; Space-Saving instead hands the smallest counter to the newcomer. Misra-Gries keeps every item seen
more than n / (k + 1) times, and Space-Saving every item seen more than n / k times. A Count-Min sketch
of the same size is computed for comparison."""

from algoviz import TracedGrid, Tracer

ITEM, COUNT, OVER = 0, 1, 2  # the columns of the counter tables
PRIME = 2147483647  # 2^31 - 1, for the Count-Min comparison: the hashing of hashing/count-min-sketch
A = [742938285, 950706376]
B = [11, 23]


class MisraGries:
    """k counters, each holding an item and a count that is never more than the item's true count."""

    def __init__(self, k: int, t: Tracer) -> None:
        self.t = t
        self.table = t.table("Misra-Gries", [str(slot + 1) for slot in range(k)], ["item", "count"])
        self.items = [""] * k  # "" is a free counter
        self.counts = [0] * k
        self.rounds = 0  # how often every counter was decremented: the most any count is too low

    def add(self, item: str) -> None:
        for slot in range(len(self.items)):
            if self.items[slot] == item:
                self.counts[slot] += 1
                self.table.set(slot, COUNT, self.counts[slot])
                return
        for slot in range(len(self.items)):
            if self.items[slot] == "":
                self.items[slot] = item
                self.counts[slot] = 1
                self.table.set_text(slot, ITEM, item)
                self.table.set(slot, COUNT, 1)
                return
        # No counter for it and none free: the item and one occurrence of every counted item cancel out.
        self.rounds += 1
        self.t.set("decrement rounds", self.rounds)
        for slot in range(len(self.items)):
            self.counts[slot] -= 1
            if self.counts[slot] == 0:
                self.items[slot] = ""
                self.table.clear(slot, ITEM)
                self.table.clear(slot, COUNT)
            else:
                self.table.set(slot, COUNT, self.counts[slot])

    def estimate(self, item: str) -> int:
        for slot in range(len(self.items)):
            if self.items[slot] == item:
                return self.counts[slot]
        return 0


class SpaceSaving:
    """k counters that are never too low: a newcomer takes over the smallest counter and its count."""

    def __init__(self, k: int, t: Tracer) -> None:
        self.table = t.table("Space-Saving", [str(slot + 1) for slot in range(k)], ["item", "count", "over"])
        self.items = [""] * k
        self.counts = [0] * k
        self.over = [0] * k  # how much of the count may belong to the items that held the counter before

    def add(self, item: str) -> None:
        for slot in range(len(self.items)):
            if self.items[slot] == item:
                self.counts[slot] += 1
                self.table.set(slot, COUNT, self.counts[slot])
                return
        for slot in range(len(self.items)):
            if self.items[slot] == "":
                self.items[slot] = item
                self.counts[slot] = 1
                self.table.set_text(slot, ITEM, item)
                self.table.set(slot, COUNT, 1)
                self.table.set(slot, OVER, 0)
                return
        smallest = 0
        for slot in range(1, len(self.items)):
            if self.counts[slot] < self.counts[smallest]:
                smallest = slot
        # The newcomer may have been seen before, up to that many times, while it held no counter.
        self.items[smallest] = item
        self.over[smallest] = self.counts[smallest]
        self.counts[smallest] += 1
        self.table.set_text(smallest, ITEM, item)
        self.table.set(smallest, COUNT, self.counts[smallest])
        self.table.set(smallest, OVER, self.over[smallest])

    def estimate(self, item: str) -> int:
        """The item's count, or -1 if it holds no counter (it was seen at most the smallest count times)."""
        for slot in range(len(self.items)):
            if self.items[slot] == item:
                return self.counts[slot]
        return -1


def code_of(word: str) -> int:
    h = 0
    for letter in word:
        h = (h * 31 + ord(letter)) & 0x7FFFFFFF
    return h


def count_min(stream: list[str], width: int, item: str) -> int:
    """A Count-Min sketch of two rows of `width` counters, as much memory as the k items and counts."""
    best = len(stream)
    for row in range(2):
        column = ((A[row] * code_of(item) + B[row]) % PRIME) % width
        counter = 0
        for seen in stream:
            if ((A[row] * code_of(seen) + B[row]) % PRIME) % width == column:
                counter += 1
        best = min(best, counter)
    return best


def run(input: dict, t: Tracer) -> None:
    k = input["counters"]
    items = input["stream"]
    t.legend("target", "Heavy")
    stream = t.symbol_queue("stream")
    for item in items:
        stream.push(item)
    misra_gries = MisraGries(k, t)
    space_saving = SpaceSaving(k, t)
    n = len(items)
    t.set("threshold", f"more than {n}/{k + 1}")
    while not stream.empty():
        item = stream.pop()
        misra_gries.add(item)
        space_saving.add(item)

    # Compare with the exact counts, which take a counter for every different item.
    distinct: list[str] = []
    for item in items:
        if item not in distinct:
            distinct.append(item)
    compare = t.table("counts", distinct, ["exact", "Misra-Gries", "Space-Saving", "Count-Min"])
    heavy: list[str] = []
    for row in range(len(distinct)):
        item = distinct[row]
        exact = items.count(item)
        compare.set(row, 0, exact)
        compare.set(row, 1, misra_gries.estimate(item))
        saved = space_saving.estimate(item)
        if saved >= 0:
            compare.set(row, 2, saved)
        else:
            compare.set_text(row, 2, "-")
        compare.set(row, 3, count_min(items, k, item))
        if exact * (k + 1) > n:
            compare.mark(row, 0, "target")
            heavy.append(f"{item} ({exact})")
    if heavy:
        t.note(f"Seen more than {n}/{k + 1} times, so certain to hold a Misra-Gries counter: {', '.join(heavy)}")
    else:
        t.note(f"No item is seen more than {n}/{k + 1} times: the counters promise nothing")
    t.note(f"Misra-Gries counts are at most {misra_gries.rounds} too low; Space-Saving counts at most 'over' too high")
