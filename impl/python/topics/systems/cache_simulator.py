"""A CPU cache: memory is read in blocks of a few words, and the cache keeps a few blocks close to the
processor. An address splits into a tag, a set index and an offset: the block may only go into the lines of
its set, and when they are all taken the line least recently used is replaced. The same addresses run
through a direct-mapped cache (one line per set), set-associative caches and a fully associative one, and
every miss is classified: compulsory (the block was never read before), capacity (even the fully
associative cache had evicted it) or conflict (only the set it maps to was too small)."""

from algoviz import Tracer

HITS, COMPULSORY, CAPACITY, CONFLICT = range(4)  # columns of the misses table
STATES = ["done", "frontier", "target", "rejected"]  # how each outcome is marked
TAG, WORDS, USED = range(3)  # columns of the cache table


class Cache:
    """`lines` lines of `block` words, grouped into sets of `ways` lines. A block may only go into the set
    numbered (block number mod sets); within the set a miss replaces the line least recently used."""

    def __init__(self, lines: int, ways: int, block: int) -> None:
        self.ways = ways
        self.sets = lines // ways
        self.block = block
        self.tag = [-1] * lines  # line w of set s is line s * ways + w; -1 while it holds nothing
        self.used = [-1] * lines  # when each line was last used

    def split(self, address: int) -> tuple[int, int, int]:
        """The address as (tag, set index, offset within the block)."""
        number = address // self.block
        return number // self.sets, number % self.sets, address % self.block

    def access(self, address: int, now: int) -> tuple[bool, int, int]:
        """Read the word at `address` at time `now`. Returns whether it hit, the line that holds its block
        now, and the tag that line held before (-1 if it was empty or the access hit)."""
        tag, index, _ = self.split(address)
        first = index * self.ways
        victim = first
        for line in range(first, first + self.ways):
            if self.tag[line] == tag:
                self.used[line] = now
                return True, line, -1
            if self.used[line] < self.used[victim]:
                victim = line  # an empty line has never been used, so it goes first
        evicted = self.tag[victim]
        self.tag[victim] = tag
        self.used[victim] = now
        return False, victim, evicted


def line_names(lines: int, ways: int) -> list[str]:
    sets = lines // ways
    if ways == 1:
        return [f"set {s}" for s in range(sets)]
    if sets == 1:
        return [f"way {w}" for w in range(ways)]
    return [f"set {s} way {w}" for s in range(sets) for w in range(ways)]


def run(input: dict, t: Tracer) -> None:
    t.legend("done", "Hit")
    t.legend("frontier", "Compulsory miss")
    t.legend("target", "Capacity miss")
    t.legend("rejected", "Conflict miss")
    block = input["block"]
    lines = input["lines"]
    addresses = input["addresses"]
    associativity = [1]
    while associativity[-1] < lines:
        associativity.append(associativity[-1] * 2)
    names = ["direct-mapped" if ways == 1 else f"{ways}-way" for ways in associativity]
    caches = [Cache(lines, ways, block) for ways in associativity]
    shown = associativity.index(input["ways"])  # the cache drawn line by line
    blocks = sorted({address // block for address in addresses})  # the blocks the program touches
    memory = t.table("memory", [f"block {b}" for b in blocks], [f"+{k}" for k in range(block)])
    for row, number in enumerate(blocks):
        for k in range(block):
            memory.set(row, k, number * block + k)
    table = t.table("cache", line_names(lines, input["ways"]), ["tag", "words", "last use"])
    counts = t.table("misses", names, ["hits", "compulsory", "capacity", "conflict"])
    tally = [[0] * 4 for _ in caches]
    for row in range(len(caches)):
        for column in range(4):
            counts.set(row, column, 0)
    seen: set[int] = set()  # blocks read at least once
    explained = [False] * 4
    for now, address in enumerate(addresses):
        tag, index, offset = caches[shown].split(address)
        t.set("address", f"{address} = tag {tag}, set {index}, offset {offset}")
        number = address // block
        first_time = number not in seen
        seen.add(number)
        results = [cache.access(address, now) for cache in caches]
        held = results[-1][0]  # did the fully associative cache, the last, still hold the block?
        kinds = []
        for row, (hit, _, _) in enumerate(results):
            if hit:
                kind = HITS
            elif first_time:
                kind = COMPULSORY
            elif not held:
                kind = CAPACITY
            else:
                kind = CONFLICT
            kinds.append(kind)
            tally[row][kind] += 1
            counts.set(row, kind, tally[row][kind])
        hit, line, evicted = results[shown]
        kind = kinds[shown]
        if not hit:
            table.set(line, TAG, tag)
            table.set_text(line, WORDS, f"{number * block}-{number * block + block - 1}")
        table.set(line, USED, now)
        table.mark(line, TAG, STATES[kind])
        memory.mark(blocks.index(number), offset, STATES[kind])
        if kind != HITS and not explained[kind]:
            explained[kind] = True
            if kind == COMPULSORY:
                t.note(f"Block {number} has never been read: a compulsory miss brings in all {block} words, "
                       f"{number * block} to {number * block + block - 1}")
            elif kind == CAPACITY:
                t.note(f"Block {number} was read before and evicted: even a fully associative cache of {lines} "
                       f"lines would have lost it. A capacity miss")
            else:
                t.note(f"Block {number} was pushed out of set {index} by other blocks that map to it, though a fully "
                       f"associative cache of the same size still holds it: a conflict miss. It replaces tag {evicted}")
    summary = ", ".join(f"{names[row]} {tally[row][HITS]}" for row in range(len(caches)))
    t.note(f"Hits out of {len(addresses)}: {summary}")
