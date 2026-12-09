"""Log-structured merge tree: writes go to a small table in memory (the memtable). When it is full
it is written out, sorted, as a new run (an SSTable) in level 0. When a level has too much in it,
its runs are merged into the level below, keeping only the newest version of each key. A lookup
searches the memtable, then the runs from newest to oldest, and stops at the first match."""

from algoviz import Tracer

FILES = 5  # slots for sorted runs: enough for two runs in level 0, the levels below, and a merge's output
LEVELS = 3  # level 2 is the bottom


class LsmTree:
    def __init__(self, t: Tracer, capacity: int, l0_runs: int, l1_size: int) -> None:
        self.t = t
        self.capacity = capacity  # entries the memtable holds before it is flushed
        self.l0_runs = l0_runs  # runs level 0 may hold before it is merged into level 1
        self.l1_size = l1_size  # entries level 1 may hold before it is merged into level 2
        self.tables = t.buckets("tables", 1 + FILES, ["mem"] + [f"sst {k}" for k in range(1, FILES + 1)])
        # What each table holds, as [key, value] pairs in the order shown; a value of None is a
        # tombstone, which records that the key was deleted.
        self.entries: list[list[list]] = [[] for _ in range(1 + FILES)]
        self.levels: list[list[int]] = [[] for _ in range(LEVELS)]  # the tables of each level, newest first
        self.unused = list(range(1, FILES + 1))

    def write(self, key: int, value: int | None) -> None:
        """Put a key, or with value None delete it, by writing to the memtable."""
        memtable = self.entries[0]
        for i in range(len(memtable)):
            if self.tables.key(0, i) == key:
                if value is not None and memtable[i][1] is not None:
                    self.tables.set_value(0, i, value)
                    memtable[i][1] = value
                    return
                self.tables.remove(0, i)  # a tombstone replaces a value, or a value a tombstone
                del memtable[i]
                break
        self.add(0, key, value)
        if len(memtable) == self.capacity:
            self.flush()

    def add(self, table: int, key: int, value: int | None) -> None:
        if value is None:
            self.tables.put(table, key, label=f"{key}: del")
        else:
            self.tables.put(table, key, value)
        self.entries[table].append([key, value])

    def take(self, table: int, i: int) -> list:
        self.tables.remove(table, i)
        return self.entries[table].pop(i)

    def flush(self) -> None:
        """Write the full memtable out, in key order, as the newest run of level 0."""
        self.t.note("The memtable is full: write it out in key order as a new run in level 0")
        if len(self.levels[0]) == self.l0_runs:
            self.t.note(f"Level 0 already holds {self.l0_runs} runs: first merge them into level 1")
            self.compact(0)
        run = self.unused.pop(0)
        memtable = self.entries[0]
        while memtable:
            smallest = 0
            for i in range(1, len(memtable)):
                if memtable[i][0] < memtable[smallest][0]:
                    smallest = i
            key, value = self.take(0, smallest)
            self.add(run, key, value)
        self.levels[0].insert(0, run)
        self.show_levels()

    def compact(self, level: int) -> None:
        """Merge every run of `level` with the run of the level below into one new run there."""
        inputs = self.levels[level] + self.levels[level + 1]  # newest first
        bottom = all(not self.levels[deeper] for deeper in range(level + 2, LEVELS))
        out = self.unused.pop(0)
        self.t.enter("compact", level=level)
        self.merge(inputs, out, bottom)
        self.t.exit()
        self.unused = sorted(self.unused + inputs)
        self.levels[level] = []
        self.levels[level + 1] = [out]
        self.show_levels()
        if level + 1 == 1 and len(self.entries[out]) > self.l1_size:
            self.t.note(f"Level 1 holds {len(self.entries[out])} entries, more than {self.l1_size}: merge it into level 2")
            self.compact(1)

    def merge(self, inputs: list[int], out: int, bottom: bool) -> None:
        """A k-way merge of sorted runs, newest first. For a key in several runs only the newest
        version is kept. At the bottom level nothing older remains, so tombstones go too."""
        while any(self.entries[run] for run in inputs):
            heads = []
            best = -1
            for j, run in enumerate(inputs):
                if not self.entries[run]:
                    heads.append(None)
                    continue
                key = self.tables.key(run, 0)
                heads.append(key)
                if best < 0 or key < heads[best]:
                    best = j  # on a tie the earlier, newer run wins
            key, value = self.take(inputs[best], 0)
            for j in range(best + 1, len(inputs)):
                if heads[j] == key:
                    self.take(inputs[j], 0)  # an older version of the same key: superseded
            if value is not None or not bottom:
                self.add(out, key, value)
            else:
                self.t.note(f"The tombstone for {key} has nothing older below it left to hide: drop it")

    def get(self, key: int) -> int | None:
        """The newest value of a key, or None if it was deleted or never written."""
        self.t.set("looking up", key)
        self.t.set("runs searched", 0)
        memtable = self.entries[0]
        for i in range(len(memtable)):
            if self.tables.key(0, i) == key:
                return self.answer(key, memtable[i][1], "memtable")
        searched = 0
        for level in range(LEVELS):
            for run in self.levels[level]:
                self.tables.probe(run)
                searched += 1
                self.t.set("runs searched", searched)
                lo = 0
                hi = len(self.entries[run]) - 1
                while lo <= hi:
                    mid = (lo + hi) // 2
                    found = self.tables.key(run, mid)
                    if found == key:
                        return self.answer(key, self.entries[run][mid][1], f"sst {run}")
                    if found < key:
                        lo = mid + 1
                    else:
                        hi = mid - 1
        self.t.set("result", "not found")
        return None

    def answer(self, key: int, value: int | None, where: str) -> int | None:
        """The first match is the newest version: report it and search no further."""
        if value is None:
            self.t.set("result", f"deleted, in {where}")
            self.t.note(f"A tombstone for {key} in {where}: the key is deleted, whatever older runs hold")
        else:
            self.t.set("result", f"{value}, in {where}")
        return value

    def show_levels(self) -> None:
        """Which tables make up each level, newest first: what a lookup reads to know where to search."""
        shown = []
        for level in range(LEVELS):
            shown.append(f"L{level}: " + (", ".join(f"sst {run}" for run in self.levels[level]) or "-"))
        self.t.set("levels", "  ".join(shown))

    def contents(self) -> dict[int, int]:
        """Every live key and its newest value, as a lookup would see them. Untraced."""
        seen: dict[int, int | None] = {}
        for table in [0] + [run for level in self.levels for run in level]:
            for key, value in self.entries[table]:
                if key not in seen:
                    seen[key] = value
        return {key: value for key, value in sorted(seen.items()) if value is not None}


def run(input: dict, t: Tracer) -> None:
    tree = LsmTree(t, input["memtable"], input["level0_runs"], input["level1_size"])
    tree.show_levels()
    for step in input["operations"]:
        if step[0] == "put":
            tree.write(step[1], step[2])
        elif step[0] == "delete":
            tree.write(step[1], None)
        elif step[0] == "get":
            tree.get(step[1])
